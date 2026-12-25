#!/usr/bin/env bash
# Start a local monod and its connected desktop simulator from any directory.
set +x
set -euo pipefail
cd "$(dirname "$0")/.."

usage() {
    cat <<'HELP'
Usage: tools/dev.sh [--live | --google | --weather] [--no-build] [simulator options]
  Default       Synthetic calendar and weather
  --live        Google Calendar and Open-Meteo
  --google      Use saved Google Calendar authorization
  --weather     Use Open-Meteo for Lisbon
  --no-build    Reuse existing binaries
  Simulator     --theme swiss|retro  --refresh-ms N  --once
HELP
}

calendar=fresh
weather=fresh
build=yes
options=()
while (($#)); do
    case $1 in
        --live) calendar=google; weather=open-meteo ;;
        --google) calendar=google ;;
        --weather) weather=open-meteo ;;
        --no-build) build=no ;;
        --theme|--refresh-ms)
            if (($# < 2)); then usage >&2; exit 2; fi
            options+=("$1" "$2")
            shift ;;
        --once) options+=("$1") ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; exit 2 ;;
    esac
    shift
done

simulator=firmware/.pio/build/desktop/program
if [[ $build == yes ]]; then
    echo "Building monod and the desktop simulator..."
    (cd server && go build .)
    .venv/bin/python -m platformio run -d firmware -e desktop --silent
elif [[ ! -x server/monod || ! -x $simulator ]]; then
    echo "Missing binaries. Run tools/dev.sh without --no-build." >&2
    exit 1
fi

# Use a private loopback port even when another monod is running.
port=$(python3 -c 'import socket
with socket.socket() as sock:
    sock.bind(("127.0.0.1", 0))
    print(sock.getsockname()[1])')
work=$(mktemp -d /tmp/mono-dev.XXXXXXXX)
server_pid=
simulator_pid=
cleanup() {
    for pid in "$simulator_pid" "$server_pid"; do
        [[ -n $pid ]] || continue
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    done
    rm -f -- "$work/server.key" "$work/cert.pem"
    rmdir -- "$work"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP

openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -days 1 \
    -subj /CN=localhost -addext 'subjectAltName=IP:127.0.0.1' \
    -keyout "$work/server.key" -out "$work/cert.pem"
MONO_DEVICE_KEY=$(openssl rand -hex 32)
export MONO_DEVICE_KEY

echo "Starting monod on 127.0.0.1:$port (calendar=$calendar, weather=$weather)"
(
    cd server
    exec ./monod -port "$port" -cert "$work/cert.pem" -key "$work/server.key" -calendar "$calendar" -weather "$weather"
) &
server_pid=$!

# Verify our own server without fetching or printing calendar data.
for attempt in {1..50}; do
    if ! kill -0 "$server_pid" 2>/dev/null; then
        echo "monod exited during startup. Check the error above." >&2
        exit 1
    fi
    if printf 'Authorization: Bearer %s\n' "$MONO_DEVICE_KEY" |
        curl -q --silent --fail --noproxy '*' --max-time 1 --cacert "$work/cert.pem" \
             --header @- --output /dev/null "https://127.0.0.1:$port/api/v1/device/config"; then
        echo "Close the simulator or press Ctrl+C to stop both."
        "$simulator" --port "$port" --connect "$work/cert.pem" "${options[@]}" &
        simulator_pid=$!
        status=0
        wait "$simulator_pid" || status=$?
        simulator_pid=
        exit "$status"
    fi
    sleep 0.1
done
echo "Timed out waiting for monod on 127.0.0.1:$port." >&2
exit 1
