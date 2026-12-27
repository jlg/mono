package main

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"reflect"
	"strings"
	"testing"
	"time"
)

func example(t *testing.T, name string) string {
	t.Helper()
	b, err := os.ReadFile("../protocol/v1/" + name + ".json")
	if err != nil {
		t.Fatal(err)
	}
	return string(b)
}

func match(t *testing.T, body, name string) {
	t.Helper()
	var got, want any
	if json.Unmarshal([]byte(body), &got) != nil || json.Unmarshal([]byte(example(t, "examples/"+name)), &want) != nil || !reflect.DeepEqual(got, want) {
		t.Fatalf("expected %s, got %s", name, body)
	}
}

func setup(t *testing.T) (*server, *time.Time) {
	t.Helper()
	zone, err := time.LoadLocation("Europe/Lisbon")
	if err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 3, 29, 2, 5, 0, 0, zone)
	var auth struct{ Authorization string }
	if err := json.Unmarshal([]byte(example(t, "examples/auth")), &auth); err != nil {
		t.Fatal(err)
	}
	return newServer(strings.TrimPrefix(auth.Authorization, "Bearer "), func() time.Time { return now }), &now
}

func request(t *testing.T, s *server, path, body string, status int) *httptest.ResponseRecorder {
	t.Helper()
	method := "GET"
	if path == ackPath || path == calendarRefreshPath || path == weatherRefreshPath {
		method = "POST"
	}
	r := httptest.NewRequest(method, path, strings.NewReader(body))
	r.Header.Set("Authorization", "Bearer synthetic-example")
	r.Header.Set("Content-Type", "application/json")
	w := httptest.NewRecorder()
	s.ServeHTTP(w, r)
	if w.Code != status {
		t.Fatalf("%s: expected %d, got %d %s", path, status, w.Code, w.Body)
	}
	if status >= 400 {
		match(t, w.Body.String(), "error."+errorsByStatus[status])
	}
	if (status == 204 || status == 202) && w.Body.Len() != 0 {
		t.Fatal("unexpected response body")
	}
	return w
}

func TestSharedExamples(t *testing.T) {
	s, now := setup(t)
	match(t, request(t, s, agendaPath, "", 200).Body.String(), "agenda")
	match(t, request(t, s, configPath, "", 200).Body.String(), "settings")
	offline(&s.weather, *now, false)
	s.calendar.fixture = func(t time.Time) (agenda, error) { return forDay(t, nil, nil), nil }
	s.calendar.updated = time.Time{}
	match(t, request(t, s, agendaPath, "", 200).Body.String(), "agenda.empty")
	*now = now.Add(5 * time.Minute)
	match(t, request(t, s, dashboardPath, "", 200).Body.String(), "dashboard.empty")
	match(t, request(t, s, hourlyPath, "", 200).Body.String(), "hourly.unavailable")

	s, now = setup(t)
	offline(&s.calendar, *now, false)
	match(t, request(t, s, agendaPath, "", 200).Body.String(), "agenda.unavailable")
	request(t, s, hourlyPath, "", 200)
	*now = now.Add(5 * time.Minute)
	match(t, request(t, s, dashboardPath, "", 200).Body.String(), "dashboard.partial")

	s, now = setup(t)
	offline(&s.weather, localDay(*now), true)
	request(t, s, agendaPath, "", 200)
	*now = now.Add(5 * time.Minute)
	match(t, request(t, s, dashboardPath, "", 200).Body.String(), "dashboard")
}

func TestAuthenticationBeforeRouting(t *testing.T) {
	s, _ := setup(t)
	for _, target := range []string{dashboardPath, "/unknown", "/api//v1/dashboard"} {
		w := httptest.NewRecorder()
		s.ServeHTTP(w, httptest.NewRequest("GET", target, nil))
		if w.Code != 401 || w.Header().Get("WWW-Authenticate") != "Bearer" || w.Header().Get("Cache-Control") != "no-store" {
			t.Fatalf("%s: status %d, headers %v", target, w.Code, w.Header())
		}
		match(t, w.Body.String(), "error.unauthorized")
	}
}

func TestInvalidRoutes(t *testing.T) {
	s, _ := setup(t)
	for _, tc := range []struct{ method, target string }{
		{"GET", "/api/v1/unknown"},
		{"HEAD", configPath},
		{"GET", "/api//v1/dashboard"},
		{"GET", "/api/v1/./dashboard"},
		{"GET", configPath + "/"},
		{"POST", dashboardPath},
		{"GET", ackPath},
		{"GET", calendarRefreshPath},
		{"POST", weatherRefreshPath + "?cursor=test"},
		{"POST", calendarRefreshPath}, // Non-empty body.
		{"POST", ackPath + "?extra=1"},
		{"GET", configPath + "?cursor=abc"},
		{"GET", agendaPath + "?cursor="},
		{"GET", hourlyPath + "?cursor=abc&extra=1"},
		{"GET", hourlyPath + "?cursor=%zz"},
	} {
		r := httptest.NewRequest(tc.method, tc.target, strings.NewReader(`{"revision":7}`))
		r.Header.Set("Authorization", s.auth)
		r.Header.Set("Content-Type", "application/json")
		w := httptest.NewRecorder()
		s.ServeHTTP(w, r)
		if w.Code != 400 || w.Header().Get("Cache-Control") != "no-store" || s.applied != 0 {
			t.Fatalf("%s %s: status %d, headers %v, applied %d", tc.method, tc.target, w.Code, w.Header(), s.applied)
		}
		match(t, w.Body.String(), "error.bad_request")
	}
}

func TestDecodedRoute(t *testing.T) {
	s, _ := setup(t)
	match(t, request(t, s, "/api/v1/device%2Fconfig", "", 200).Body.String(), "settings")
}

type interruptedBody struct{ io.Reader }

func (b interruptedBody) Read(p []byte) (int, error) {
	n, err := b.Reader.Read(p)
	if n > 0 {
		return n, io.ErrUnexpectedEOF
	}
	return n, err
}

func TestAckBody(t *testing.T) {
	const ack = `{"revision":7}`
	full := ack + strings.Repeat(" ", 128-len(ack))
	for _, tc := range []struct {
		name   string
		body   io.Reader
		status int
	}{
		{"at limit", strings.NewReader(full), 204},
		{"oversized", strings.NewReader(full + " "), 400},
		{"invalid UTF-8", strings.NewReader(`{"revision":7,"extra":"` + "\xff" + `"}`), 400},
		{"trailing data", strings.NewReader(ack + "!"), 400},
		{"read failure", interruptedBody{strings.NewReader(ack)}, 400},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s, _ := setup(t)
			r := httptest.NewRequest("POST", ackPath, tc.body)
			r.ContentLength = -1
			r.Header.Set("Authorization", s.auth)
			r.Header.Set("Content-Type", "application/json")
			w := httptest.NewRecorder()
			s.ServeHTTP(w, r)
			if w.Code != tc.status || (tc.status == 400 && s.applied != 0) {
				t.Fatalf("status %d, applied %d", w.Code, s.applied)
			}
		})
	}
}

func TestConfigTagMatching(t *testing.T) {
	s, _ := setup(t)
	for _, tc := range []struct {
		tags   []string
		status int
	}{
		{[]string{`"6", "17"`}, 200},
		{[]string{`"6", W/"7"`}, 304},
		{[]string{`"6"`, `"7"`}, 304},
		{[]string{"*"}, 304},
	} {
		r := httptest.NewRequest("GET", configPath, nil)
		r.Header.Set("Authorization", s.auth)
		r.Header["If-None-Match"] = tc.tags
		w := httptest.NewRecorder()
		s.ServeHTTP(w, r)
		if w.Code != tc.status || w.Header().Get("ETag") != `"7"` || (w.Code == 304 && w.Body.Len() != 0) {
			t.Fatalf("tags %v: status %d, headers %v, body length %d", tc.tags, w.Code, w.Header(), w.Body.Len())
		}
	}
}

func TestConfig(t *testing.T) {
	s, _ := setup(t)
	tag := request(t, s, configPath, "", 200).Header().Get("ETag")
	if tag != `"7"` {
		t.Fatal(tag)
	}
	for _, headers := range [][]string{nil, {"Bearer wrong"}, {s.auth, s.auth}, {s.auth}} {
		r := httptest.NewRequest("GET", configPath, nil)
		r.Header["Authorization"] = headers
		r.Header.Set("If-None-Match", tag)
		w := httptest.NewRecorder()
		s.ServeHTTP(w, r)
		if len(headers) == 1 && headers[0] == s.auth {
			if w.Code != 304 || w.Body.Len() != 0 || w.Header().Get("ETag") != tag {
				t.Fatal("conditional GET failed")
			}
		} else {
			if w.Code != 401 || w.Header().Get("WWW-Authenticate") != "Bearer" || w.Header().Get("ETag") != "" {
				t.Fatal("expected authentication challenge")
			}
			match(t, w.Body.String(), "error.unauthorized")
		}
	}
	for _, bad := range []string{example(t, "invalid/ack.zero"), "{}", `{"revision":7}{}`, `{"revision":"7"}`, `{"revision":2147483648}`, `{"revision":7}` + strings.Repeat(" ", 115)} {
		request(t, s, ackPath, bad, 400)
	}
	request(t, s, ackPath, `{"revision":8}`, 409)
	if s.applied != 0 {
		t.Fatal("applied bad revision")
	}
	request(t, s, ackPath, example(t, "examples/ack"), 204)
	s.desired.Revision++
	request(t, s, ackPath, `{"revision":7,"extra":{"future":true}}`, 204)
	request(t, s, ackPath, `{"revision":6}`, 204)
	if s.applied != 7 {
		t.Fatal("lost pending revision")
	}
}

func TestSnapshots(t *testing.T) {
	s, now := setup(t)
	s.calendar.fixture = func(now time.Time) (agenda, error) {
		var titles []string
		var events []appointment
		for i := range 19 {
			name := fmt.Sprintf("%02d", i) + strings.Repeat("🌧<&", 40)
			titles = append(titles, name)
			events = append(events, appointment{name, now, now.Add(time.Hour)})
		}
		return forDay(now, titles, events), nil
	}
	path := agendaPath
	var all []string
	var events []appointment
	for i := 0; i < 40; i++ {
		w := request(t, s, path, "", 200)
		var got struct {
			agenda
			Cursor string `json:"nextCursor"`
		}
		if json.Unmarshal(w.Body.Bytes(), &got) != nil || w.Body.Len() > 4096 || len(got.Events) > 8 || len(got.AllDay) > 8 || len(got.Events)+len(got.AllDay) == 0 {
			t.Fatal("invalid page")
		}
		all = append(all, got.AllDay...)
		events = append(events, got.Events...)
		if got.Cursor == "" {
			break
		}
		if i == 0 {
			request(t, s, hourlyPath+"?cursor="+got.Cursor, "", 410)
			s.calendar.value = agenda{}
		}
		path = agendaPath + "?cursor=" + got.Cursor
	}
	if len(all) != 19 || len(events) != 19 {
		t.Fatal("incomplete snapshot")
	}
	for i, name := range all {
		if len([]rune(name)) != 96 || !strings.HasPrefix(name, fmt.Sprintf("%02d", i)) || events[i].Title != name {
			t.Fatal("title or ordering")
		}
	}
	*now = now.Add(5 * time.Minute)
	request(t, s, path, "", 410)
	request(t, s, agendaPath+"?cursor=x&cursor=y", "", 400)
}

func TestRefreshExpiresOnlySelectedSnapshots(t *testing.T) {
	for _, tc := range []struct{ refresh, detail, other string }{
		{calendarRefreshPath, agendaPath, hourlyPath},
		{weatherRefreshPath, hourlyPath, agendaPath},
	} {
		t.Run(tc.refresh, func(t *testing.T) {
			s, now := setup(t)
			s.calendar.record(*now, forDay(*now, strings.Fields("A B C D E F G H I"), nil), nil)
			continuation := func(path, status string) string {
				t.Helper()
				w := request(t, s, path, "", 200)
				var p struct {
					freshness
					Cursor string `json:"nextCursor"`
				}
				if json.Unmarshal(w.Body.Bytes(), &p) != nil || p.Status != status || p.Cursor == "" {
					t.Fatalf("expected a paginated %s response from %s", status, path)
				}
				return path + "?cursor=" + p.Cursor
			}
			first := continuation(tc.detail, "fresh")
			other := continuation(tc.other, "fresh")
			second := continuation(tc.detail, "fresh")
			// Leave the refresh pending until both readers have retried.
			s.calendar.fixture, s.weather.fixture = nil, nil
			request(t, s, tc.refresh, "", 202)
			request(t, s, first, "", 410)
			request(t, s, second, "", 410)
			request(t, s, other, "", 200)
			request(t, s, continuation(tc.detail, "stale"), "", 200)
		})
	}
}

func TestHourly(t *testing.T) {
	s, now := setup(t)
	*now = time.Date(2026, 10, 25, 0, 55, 0, 0, now.Location())
	path := hourlyPath
	var hours []hour
	for range 2 {
		w := request(t, s, path, "", 200)
		var p struct {
			hourly
			Cursor string `json:"nextCursor"`
		}
		if json.Unmarshal(w.Body.Bytes(), &p) != nil || len(p.Hours) != 12 || w.Body.Len() > 2048 {
			t.Fatal("invalid hourly page")
		}
		hours = append(hours, p.Hours...)
		path = hourlyPath + "?cursor=" + p.Cursor
	}
	if path != hourlyPath+"?cursor=" {
		t.Fatal("extra continuation")
	}
	var shared hourly
	if err := json.Unmarshal([]byte(example(t, "examples/hourly")), &shared); err != nil {
		t.Fatal(err)
	}
	for i, h := range shared.Hours {
		if !hours[i+1].Time.Equal(h.Time) {
			t.Fatal("lost repeated Lisbon hour")
		}
	}
}

func TestConcurrentRequests(t *testing.T) {
	s, _ := setup(t)
	for i := range 30 {
		t.Run(fmt.Sprint(i), func(t *testing.T) {
			t.Parallel()
			request(t, s, []string{dashboardPath, agendaPath, hourlyPath}[i%3], "", http.StatusOK)
		})
	}
}

func TestAckIntegerNotation(t *testing.T) {
	for _, name := range []string{"ack.decimal", "ack.exponent", "ack.fraction"} {
		t.Run(name, func(t *testing.T) {
			s, _ := setup(t)
			request(t, s, ackPath, example(t, "invalid/"+name), 400)
			if s.applied != 0 {
				t.Fatal("applied invalid revision")
			}
		})
	}
	s, _ := setup(t)
	request(t, s, ackPath, `{"revision":2147483647}`, 409)
	request(t, s, ackPath, `{"revision":7,"extra":{"future":1.5}}`, 204)
}

func TestRefreshRoutes(t *testing.T) {
	s, now := setup(t)
	first := s.dashboard(*now)
	for _, path := range []string{calendarRefreshPath, weatherRefreshPath} {
		w := httptest.NewRecorder()
		s.ServeHTTP(w, httptest.NewRequest("POST", path, nil))
		if w.Code != 401 {
			t.Fatal("missing authentication")
		}
		r := httptest.NewRequest("POST", path+"?cursor=test", nil)
		r.Header.Set("Authorization", s.auth)
		w = httptest.NewRecorder()
		s.ServeHTTP(w, r)
		if w.Code != 400 || s.calendar.pending || s.weather.pending {
			t.Fatal("invalid request triggered work")
		}
		*now = now.Add(time.Second)
		request(t, s, path, "", 202)
		d := s.dashboard(*now)
		if path == calendarRefreshPath {
			if !d.Calendar.Updated.Equal(*now) || !d.Weather.Updated.Equal(*first.Weather.Updated) {
				t.Fatal("calendar fixture isolation")
			}
		} else if !d.Weather.Updated.Equal(*now) || !d.Calendar.Updated.Equal(*first.Calendar.Updated) {
			t.Fatal("weather fixture isolation")
		}
		first = d
	}
}
