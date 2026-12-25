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

	dashboardLimit = 2048
	agendaLimit    = 4096
	hourlyLimit    = 2048
	configLimit    = 1024
	ackLimit       = 128
	errorLimit     = 256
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
	if status == http.StatusNoContent {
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
	auth := r.Header.Values("Authorization")
	if len(auth) != 1 || subtle.ConstantTimeCompare([]byte(s.auth), []byte(auth[0])) != 1 {
		w.Header().Set("WWW-Authenticate", "Bearer")
		respond(w, http.StatusUnauthorized, nil, errorLimit)
		return
	}

	path := r.URL.Path
	if r.Method == http.MethodPost && path == ackPath && r.URL.RawQuery == "" {
		respond(w, s.ack(r), nil, errorLimit)
		return
	}

	cursor, valid := parseCursor(r.URL)
	if r.Method != http.MethodGet || !valid {
		respond(w, http.StatusBadRequest, nil, errorLimit)
		return
	}

	switch path {
	case dashboardPath:
		s.mu.Lock()
		data := s.dashboard(s.now().Truncate(time.Second))
		s.mu.Unlock()
		respond(w, http.StatusOK, data, dashboardLimit)
	case agendaPath, hourlyPath:
		limit := hourlyLimit
		if path == agendaPath {
			limit = agendaLimit
		}
		s.mu.Lock()
		status, data := s.detail(path, cursor, s.now().Truncate(time.Second), limit)
		s.mu.Unlock()
		respond(w, status, data, limit)
	case configPath:
		s.serveConfig(w, r)
	default:
		respond(w, http.StatusBadRequest, nil, errorLimit)
	}
}

func parseCursor(u *url.URL) (string, bool) {
	q, err := url.ParseQuery(u.RawQuery)
	if err != nil {
		return "", false
	}
	if len(q) == 0 {
		return "", true
	}
	if u.Path != agendaPath && u.Path != hourlyPath {
		return "", false
	}
	cursor := q.Get("cursor")
	return cursor, len(q) == 1 && len(q["cursor"]) == 1 && cursorPattern.MatchString(cursor)
}

func (s *server) serveConfig(w http.ResponseWriter, r *http.Request) {
	s.mu.Lock()
	config := s.desired
	s.mu.Unlock()

	tag := strconv.Quote(strconv.Itoa(config.Revision))
	w.Header().Set("ETag", tag)
	for _, line := range r.Header.Values("If-None-Match") {
		for _, value := range strings.Split(line, ",") {
			value = strings.TrimSpace(value)
			if value == "*" || strings.TrimPrefix(value, "W/") == tag {
				w.WriteHeader(http.StatusNotModified)
				return
			}
		}
	}
	respond(w, http.StatusOK, config, configLimit)
}

func (s *server) ack(r *http.Request) int {
	media, _, err := mime.ParseMediaType(r.Header.Get("Content-Type"))
	if err != nil || media != "application/json" {
		return 400
	}
	b, err := io.ReadAll(io.LimitReader(r.Body, ackLimit+1))
	var fields map[string]json.RawMessage
	var revision int
	if err != nil || len(b) > ackLimit || !utf8.Valid(b) || json.Unmarshal(b, &fields) != nil {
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
