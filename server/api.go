package main

import (
	"crypto/subtle"
	"encoding/json"
	"io"
	"mime"
	"net/http"
	"net/url"
	"regexp"
	"strconv"
	"strings"
	"sync"
	"time"
	"unicode/utf8"
)

const (
	dashboardPath = "/api/v1/dashboard"
	agendaPath    = "/api/v1/calendar/today"
	hourlyPath    = "/api/v1/weather/hourly"
	configPath    = "/api/v1/device/config"
	ackPath       = configPath + "/ack"
)

type settings struct {
	Revision   int     `json:"revision"`
	Theme      string  `json:"theme"`
	Navigation int     `json:"navigationMs"`
	Sleep      int     `json:"sleepSeconds"`
	Reset      int     `json:"resetSeconds"`
	Local      string  `json:"resetLocal"`
	MPD        address `json:"mpd"`
}
type address struct {
	Host string `json:"host"`
	Port int    `json:"port"`
}

type server struct {
	auth      string
	now       func() time.Time
	mu        sync.Mutex
	calendar  cache[agenda]
	weather   cache[forecast]
	desired   settings
	applied   int
	snapshots []snapshot
}

func newServer(key string, now func() time.Time) *server {
	return &server{
		auth:     "Bearer " + key,
		now:      now,
		calendar: cache[agenda]{load: fixtureCalendar, ttl: 15 * time.Minute},
		weather:  cache[forecast]{load: fixtureWeather, ttl: time.Hour},
		desired:  settings{7, "swiss", 1000, 600, 3600, "06:00", address{"moode.local", 6600}},
	}
}

type calendarSummary struct {
	freshness
	*appointments
}
type weatherSummary struct {
	freshness
	*daily
}
type dashboard struct {
	Clock    clock           `json:"clock"`
	Calendar calendarSummary `json:"calendar"`
	Weather  weatherSummary  `json:"weather"`
}

func (s *server) dashboard(now time.Time) dashboard {
	cal, a := s.calendar.read(now)
	weather, f := s.weather.read(now)
	var d *daily
	if f != nil {
		d = &f.daily
	}
	return dashboard{localClock(now), calendarSummary{cal, a.upcoming(now)}, weatherSummary{weather, d}}
}

var errorsByStatus = map[int]string{400: "bad_request", 401: "unauthorized", 409: "unknown_revision", 410: "expired_cursor", 503: "unavailable"}
var cursorPattern = regexp.MustCompile("^[A-Za-z0-9_-]{1,64}$")
var tokenPattern = regexp.MustCompile("^[A-Za-z0-9._~+/-]{1,128}={0,2}$")

func respond(w http.ResponseWriter, status int, data any, limit int) {
	if status == 304 || status == 204 {
		w.WriteHeader(status)
		return
	}
	body, err := json.Marshal(data)
	if err != nil || len(body) > limit {
		status = 503
	}
	if code, ok := errorsByStatus[status]; ok {
		body, _ = json.Marshal(map[string]string{"error": code})
	}
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	w.Write(body)
}

func (s *server) ServeHTTP(w http.ResponseWriter, r *http.Request) {
	w.Header().Set("Cache-Control", "no-store")
	if len(r.Header.Values("Authorization")) != 1 || subtle.ConstantTimeCompare([]byte(s.auth), []byte(r.Header.Get("Authorization"))) != 1 {
		w.Header().Set("WWW-Authenticate", "Bearer")
		respond(w, 401, nil, 256)
		return
	}
	path := r.URL.Path
	if path == ackPath && r.Method == "POST" && r.URL.RawQuery == "" {
		respond(w, s.ack(r), nil, 256)
		return
	}
	q, err := url.ParseQuery(r.URL.RawQuery)
	detail := path == agendaPath || path == hourlyPath
	cursor := q.Get("cursor")
	validCursor := detail && len(q) == 1 && len(q["cursor"]) == 1 && cursorPattern.MatchString(cursor)
	if err != nil || r.Method != "GET" || (len(q) > 0 && !validCursor) {
		respond(w, 400, nil, 256)
		return
	}
	s.mu.Lock()
	now := s.now().Truncate(time.Second)
	status, limit := 200, 2048
	var data any
	switch path {
	case dashboardPath:
		data = s.dashboard(now)
	case agendaPath, hourlyPath:
		if path == agendaPath {
			limit = 4096
		}
		status, data = s.detail(path, cursor, now, limit)
	case configPath:
		limit = 1024
		tag := strconv.Quote(strconv.Itoa(s.desired.Revision))
		w.Header().Set("ETag", tag)
		data = s.desired
		for _, line := range r.Header.Values("If-None-Match") {
			for _, v := range strings.Split(line, ",") {
				v = strings.TrimSpace(v)
				if v == "*" || strings.TrimPrefix(v, "W/") == tag {
					status = 304
				}
			}
		}
	default:
		status = 400
	}
	s.mu.Unlock()
	respond(w, status, data, limit)
}

func (s *server) ack(r *http.Request) int {
	media, _, err := mime.ParseMediaType(r.Header.Get("Content-Type"))
	if err != nil || media != "application/json" {
		return 400
	}
	b, err := io.ReadAll(io.LimitReader(r.Body, 129))
	var fields map[string]json.RawMessage
	var revision int
	if err != nil || len(b) > 128 || !utf8.Valid(b) || json.Unmarshal(b, &fields) != nil {
		return 400
	}
	if json.Unmarshal(fields["revision"], &revision) != nil || revision < 1 || revision > 2147483647 {
		return 400
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if revision > s.desired.Revision {
		return 409
	}
	s.applied = max(s.applied, revision)
	return 204
}
