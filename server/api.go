package main

import (
	"bufio"
	"crypto/subtle"
	"encoding/json"
	"io"
	"mime"
	"net/http"
	"net/url"
	"path"
	"regexp"
	"slices"
	"strconv"
	"strings"
	"sync"
	"time"
	"unicode/utf8"
)

const (
	dashboardPath       = "/api/v1/dashboard"
	agendaPath          = "/api/v1/calendar/today"
	hourlyPath          = "/api/v1/weather/hourly"
	calendarRefreshPath = "/api/v1/calendar/refresh"
	weatherRefreshPath  = "/api/v1/weather/refresh"
	configPath          = "/api/v1/device/config"
	ackPath             = configPath + "/ack"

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
	http.Handler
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
	s := &server{
		auth:     "Bearer " + key,
		now:      now,
		calendar: cache[agenda]{fixture: fixtureCalendar, wake: make(chan struct{}, 1), ttl: 15 * time.Minute},
		weather:  cache[forecast]{fixture: fixtureWeather, wake: make(chan struct{}, 1), ttl: time.Hour},
		desired:  settings{7, "swiss", 1000, 600, 3600, "06:00", address{"moode.local", 6600}},
	}
	mux := http.NewServeMux()
	mux.HandleFunc("GET "+dashboardPath, withoutQuery(s.serveDashboard))
	mux.HandleFunc("GET "+agendaPath, s.serveDetail(agendaLimit))
	mux.HandleFunc("GET "+hourlyPath, s.serveDetail(hourlyLimit))
	mux.HandleFunc("POST "+calendarRefreshPath, serveRefresh(s, &s.calendar, agendaPath))
	mux.HandleFunc("POST "+weatherRefreshPath, serveRefresh(s, &s.weather, hourlyPath))
	mux.HandleFunc("GET "+configPath, withoutQuery(s.serveConfig))
	mux.HandleFunc("POST "+ackPath, s.serveAck)
	mux.HandleFunc("/", badRequest)
	s.Handler = s.authenticate(validateRequest(mux))
	return s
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
	s.mu.Lock()
	defer s.mu.Unlock()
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

func badRequest(w http.ResponseWriter, _ *http.Request) {
	respond(w, http.StatusBadRequest, nil, errorLimit)
}

func (s *server) authenticate(next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Cache-Control", "no-store")
		auth := r.Header.Values("Authorization")
		if len(auth) != 1 || subtle.ConstantTimeCompare([]byte(s.auth), []byte(auth[0])) != 1 {
			w.Header().Set("WWW-Authenticate", "Bearer")
			respond(w, http.StatusUnauthorized, nil, errorLimit)
			return
		}

		next.ServeHTTP(w, r)
	})
}

func validateRequest(next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		// ServeMux accepts HEAD for GET and redirects unclean paths. V1 rejects both.
		if r.Method == http.MethodHead || path.Clean(r.URL.Path) != r.URL.Path {
			badRequest(w, r)
			return
		}
		// V1 matches the decoded path, including escaped slashes.
		if r.URL.RawPath != "" {
			r = r.Clone(r.Context())
			r.URL.RawPath = ""
		}
		next.ServeHTTP(w, r)
	})
}

func withoutQuery(next http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		q, err := url.ParseQuery(r.URL.RawQuery)
		if err != nil || len(q) != 0 {
			respond(w, http.StatusBadRequest, nil, errorLimit)
			return
		}
		next(w, r)
	}
}

func (s *server) serveDashboard(w http.ResponseWriter, r *http.Request) {
	data := s.dashboard(s.now().Truncate(time.Second))
	respond(w, http.StatusOK, data, dashboardLimit)
}

func (s *server) serveDetail(limit int) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		q, err := url.ParseQuery(r.URL.RawQuery)
		cursor := q.Get("cursor")
		validCursor := len(q) == 1 && len(q["cursor"]) == 1 && cursorPattern.MatchString(cursor)
		if err != nil || (len(q) > 0 && !validCursor) {
			respond(w, http.StatusBadRequest, nil, errorLimit)
			return
		}
		s.mu.Lock()
		status, data := s.detail(r.URL.Path, cursor, s.now().Truncate(time.Second), limit)
		s.mu.Unlock()
		respond(w, status, data, limit)
	}
}

func serveRefresh[T any](s *server, c *cache[T], detailPath string) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		var b [1]byte
		if n, err := io.ReadFull(r.Body, b[:]); r.URL.RawQuery != "" || n != 0 || err != io.EOF {
			badRequest(w, r)
			return
		}
		s.mu.Lock()
		// Coalesce requests until the worker publishes. Local fixtures run on the next read.
		if !c.pending {
			c.pending = true
			// Stored pages already encode the provider's previous freshness.
			s.snapshots = slices.DeleteFunc(s.snapshots, func(snap snapshot) bool {
				return snap.path == detailPath
			})
			if c.fixture == nil {
				c.wake <- struct{}{}
			}
		}
		s.mu.Unlock()
		w.WriteHeader(http.StatusAccepted)
	}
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

func (s *server) serveAck(w http.ResponseWriter, r *http.Request) {
	if r.URL.RawQuery != "" {
		respond(w, http.StatusBadRequest, nil, errorLimit)
		return
	}
	respond(w, s.ack(r), nil, errorLimit)
}

func (s *server) ack(r *http.Request) int {
	media, _, err := mime.ParseMediaType(r.Header.Get("Content-Type"))
	if err != nil || media != "application/json" {
		return 400
	}
	// EOF before the extra byte proves the entire body fits, including whitespace.
	b, err := bufio.NewReaderSize(r.Body, ackLimit+1).Peek(ackLimit + 1)
	var fields map[string]json.RawMessage
	var revision int
	if err != io.EOF || !utf8.Valid(b) || json.Unmarshal(b, &fields) != nil {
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
