package main

import (
	"context"
	"net/http"
	"os"
	"strings"
	"testing"
	"time"
)

func googleSample(t *testing.T, name string) string {
	t.Helper()
	data, err := os.ReadFile("testdata/google-" + name + ".json")
	if err != nil {
		t.Fatal(err)
	}
	return string(data)
}

func testAccess(context.Context) (string, error) { return "synthetic", nil }

func TestCalendarPages(t *testing.T) {
	s, now := setup(t)
	client := providerClient()
	calls := 0
	client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
		calls++
		q := req.URL.Query()
		if req.URL.Host != "www.googleapis.com" || req.Header.Get("Authorization") != "Bearer synthetic" ||
			q.Get("singleEvents") != "true" || q.Get("timeMin") != "2026-03-29T00:00:00Z" || q.Get("timeMax") != "2026-03-30T00:00:00+01:00" || q.Get("timeZone") != "Europe/Lisbon" {
			t.Fatal("calendar query")
		}
		switch calls {
		case 1:
			return reply(200, googleSample(t, "first")), nil
		case 2:
			if q.Get("pageToken") != "more+events" {
				t.Fatal("missing continuation")
			}
			return reply(200, googleSample(t, "last")), nil
		default:
			if q.Has("pageToken") || !strings.Contains(req.URL.EscapedPath(), "other%2Ftest") {
				t.Fatal("second calendar")
			}
			return reply(200, `{"items":[]}`), nil
		}
	})
	fetch := googleCalendar(client, testAccess, []string{"primary", "other/test"})
	a, err := fetch(t.Context(), *now)
	if err != nil || calls != 3 {
		t.Fatal("calendar refresh", err)
	}
	s.calendar.fixture = nil
	s.calendar.record(*now, a, nil)
	match(t, request(t, s, agendaPath, "", 200).Body.String(), "agenda")
}

func TestCalendarFailure(t *testing.T) {
	_, now := setup(t)
	for _, bad := range []string{`{}`, `{"items":null}`, `{"items":[{}]}`, `{"items":[{"start":{"date":"2026-03-29"},"end":{"dateTime":"2026-03-29T04:30:00Z"}}]}`, googleSample(t, "first"), "offline"} {
		client := providerClient()
		client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
			if !req.URL.Query().Has("pageToken") {
				return reply(200, googleSample(t, "first")), nil
			}
			if bad == "offline" {
				return reply(503, "private details"), nil
			}
			return reply(200, bad), nil
		})
		fetch := googleCalendar(client, testAccess, []string{"primary"})
		if a, err := fetch(t.Context(), *now); err == nil || len(a.Events) > 0 || strings.Contains(err.Error(), "private") {
			t.Fatal("published partial response or leaked data")
		}
	}
}

func TestCalendarAutumn(t *testing.T) {
	_, now := setup(t)
	date := time.Date(2026, 10, 25, 0, 45, 0, 0, now.Location())
	client := providerClient()
	client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
		q := req.URL.Query()
		if q.Get("timeMin") != "2026-10-25T00:00:00+01:00" || q.Get("timeMax") != "2026-10-26T00:00:00Z" {
			t.Fatal("wrong day bounds")
		}
		return reply(200, `{"items":[{"start":{"dateTime":"2026-10-25T01:15:00+01:00"},"end":{"dateTime":"2026-10-25T01:15:00Z"}}]}`), nil
	})
	a, err := googleCalendar(client, testAccess, []string{"primary"})(t.Context(), date)
	if err != nil || len(a.Events) != 1 || a.Events[0].Title != "Busy" || a.Events[0].End.Sub(a.Events[0].Start) != time.Hour {
		t.Fatal("lost repeated hour")
	}
}

func TestAgendaDeviceLimit(t *testing.T) {
	_, now := setup(t)
	items := make([]googleEvent, 129)
	for i := range items {
		items[i].Start.Date = "2026-03-29"
		items[i].End.Date = "2026-03-30"
	}
	if _, err := googleAgenda(*now, items[:128]); err != nil {
		t.Fatal(err)
	}
	if _, err := googleAgenda(*now, items); err == nil {
		t.Fatal("accepted a seventeenth page")
	}
	for i := range items {
		items[i].Summary = strings.Repeat("<", 96)
	}
	if _, err := googleAgenda(*now, items[:128]); err == nil {
		t.Fatal("ignored JSON escaping")
	}
}
