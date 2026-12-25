"""Exercise the desktop client against temporary loopback fixtures."""

import os
from pathlib import Path
import secrets
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def stop(server):
    if server:
        server.terminate()
        if server.wait(timeout=10) != 0:
            raise RuntimeError("Fixture server failed")


def session(directory, providers=False):
    cert = directory / "cert.pem"
    key = directory / "server.key"
    server = directory / "monod"
    if providers:
        server = directory / "providers.test"
        run("go", "test", "-c", "-o", server, ".", cwd=ROOT / "server")
    else:
        run("go", "build", "-o", server, ".", cwd=ROOT / "server")
    run("openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
        "-subj", "/CN=localhost", "-addext", "subjectAltName=IP:127.0.0.1",
        "-keyout", key, "-out", cert, stderr=subprocess.DEVNULL)
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        address = sock.getsockname()
    env = dict(os.environ, MONO_DEVICE_KEY=secrets.token_hex(32), SDL_VIDEODRIVER="dummy",
               MONO_TEST_CERT=str(cert), MONO_TEST_KEY=str(key), MONO_TEST_PORT=str(address[1]))
    print("Testing provider responses" if providers else "Testing fixtures", flush=True)
    fixture = None
    phases = ["fresh", "offline", "partial", "empty", "stall"]
    with socket.socket() as stall, subprocess.Popen(
        [ROOT / "firmware/.pio/build/desktop/program"], env=env,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True
    ) as client:
        try:
            for line in client.stdout:
                print(line, end="")
                if not line.startswith("fixture "):
                    continue
                mode = line.split()[1]
                if not phases or phases.pop(0) != mode:
                    raise RuntimeError("Unexpected fixture phase")
                stop(fixture)
                fixture = None
                if mode == "stall":
                    stall.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                    stall.bind(address)
                    stall.listen()
                elif mode != "offline":
                    calendar = "unavailable" if mode == "partial" else mode
                    if providers:
                        fixture = subprocess.Popen(
                            [server, "-test.run=^TestProviderServer$"], cwd=ROOT / "server",
                            env=dict(env, MONO_TEST_PROVIDERS=mode))
                    else:
                        fixture = subprocess.Popen(
                            [server, "-cert", cert, "-key", key, "-port", str(address[1]),
                             "-calendar", calendar], env=env, stderr=subprocess.DEVNULL)
                    for _ in range(100):
                        if fixture.poll() is not None:
                            raise RuntimeError("Fixture startup failed")
                        try:
                            with socket.create_connection(address, timeout=0.1):
                                break
                        except OSError:
                            time.sleep(0.02)
                    else:
                        raise RuntimeError("Fixture startup timed out")
                client.stdin.write("\n")
                client.stdin.flush()
            if client.wait() or phases:
                raise RuntimeError("Integration checks failed")
        finally:
            if client.poll() is None:
                client.terminate()
            stop(fixture)


if __name__ == "__main__":
    os.chdir(ROOT)
    pio = [sys.executable, "-m", "platformio"]
    run(*pio, "test", "-d", "firmware", "-e", "desktop", "--without-testing")
    try:
        with tempfile.TemporaryDirectory() as tmp:
            session(Path(tmp))
            run("go", "test", "-count=1", "-run", "^TestGoogleAuthorization$", ".",
                cwd=ROOT / "server", env=dict(os.environ, MONO_TEST_OAUTH="1"))
            session(Path(tmp), providers=True)
    finally:
        run(*pio, "run", "-d", "firmware", "-e", "desktop")
