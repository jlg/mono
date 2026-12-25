package main

import (
	"context"
	"errors"
	"net/http"
	"os"
	"os/signal"
	"sync"
	"syscall"
	"testing"
	"time"
)

// tools/check_integration.py runs this test as a temporary HTTPS server.
// The simulator sees the normal API. Only outbound provider traffic is synthetic.
func TestProviderServer(t *testing.T) {
	mode := os.Getenv("MONO_TEST_PROVIDERS")
	if mode == "" {
		t.Skip("requires the simulator integration helper")
	}
	_, now := setup(t)
	s := newServer(os.Getenv("MONO_DEVICE_KEY"), func() time.Time { return *now })
	first, last := googleSample(t, "first"), googleSample(t, "last")
	weatherBody, err := os.ReadFile("testdata/open-meteo.json")
	if err != nil {
		t.Fatal(err)
	}
	client := providerClient()
	client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
		switch req.URL.Host {
		case "api.open-meteo.com":
			return reply(200, string(weatherBody)), nil
		case "oauth2.googleapis.com":
			return reply(200, `{"access_token":"synthetic","expires_in":3600}`), nil
		case "www.googleapis.com":
			if req.Header.Get("Authorization") != "Bearer synthetic" {
				return reply(401, ""), nil
			}
			if mode == "empty" {
				return reply(200, `{"items":[]}`), nil
			}
			if !req.URL.Query().Has("pageToken") {
				return reply(200, first), nil
			}
			if mode == "partial" {
				return reply(503, ""), nil
			}
			return reply(200, last), nil
		}
		return nil, errors.New("unexpected provider")
	})

	t.Chdir(t.TempDir())
	t.Setenv("MONO_GOOGLE_CALENDARS", "primary")
	if err := os.Mkdir("data", 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile("data/credentials.json", []byte(`{"installed":{"client_id":"test","client_secret":"synthetic"}}`), 0600); err != nil {
		t.Fatal(err)
	}
	if err := saveRefresh(googleTokenFile, "synthetic"); err != nil {
		t.Fatal(err)
	}
	calendar, err := configuredCalendar(client)
	if err != nil {
		t.Fatal(err)
	}
	weather, err := openMeteo(client, 38.7, -9.1)
	if err != nil {
		t.Fatal(err)
	}
	s.calendar.fixture = nil
	s.weather.fixture = nil
	ctx, stop := signal.NotifyContext(t.Context(), syscall.SIGTERM)
	var workers sync.WaitGroup
	defer workers.Wait()
	defer stop()
	workers.Go(func() { refresh(ctx, s, "calendar", &s.calendar, calendar) })
	workers.Go(func() { refresh(ctx, s, "weather", &s.weather, weather) })
	// Start listening only after both initial attempts, including the expected outage.
	deadline := time.Now().Add(time.Second)
	for {
		s.mu.Lock()
		ready := (!s.calendar.updated.IsZero() || s.calendar.failed) && (!s.weather.updated.IsZero() || s.weather.failed)
		s.mu.Unlock()
		if ready {
			break
		}
		if time.Now().After(deadline) {
			t.Fatal("provider startup timed out")
		}
		time.Sleep(time.Millisecond)
	}
	d := s.dashboard(*now)
	if d.Weather.Status != "fresh" || d.Weather.Low != -2 || (mode == "partial") != (d.Calendar.Status == "unavailable") {
		t.Fatal("provider status")
	}
	srv := http.Server{Addr: "127.0.0.1:" + os.Getenv("MONO_TEST_PORT"), Handler: s}
	workers.Go(func() {
		<-ctx.Done()
		timeout, cancel := context.WithTimeout(context.Background(), 5*time.Second)
		defer cancel()
		if err := srv.Shutdown(timeout); err != nil {
			t.Error(err)
		}
	})
	if err := srv.ListenAndServeTLS(os.Getenv("MONO_TEST_CERT"), os.Getenv("MONO_TEST_KEY")); err != http.ErrServerClosed {
		t.Fatal(err)
	}
}
