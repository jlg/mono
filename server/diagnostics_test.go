package main

import (
	"bytes"
	"context"
	"errors"
	"log"
	"net"
	"net/http"
	"strings"
	"testing"
	"testing/synctest"
	"time"

	"golang.org/x/oauth2"
)

func TestRefreshDiagnostics(t *testing.T) {
	var output bytes.Buffer
	previous := log.Writer()
	log.SetOutput(&output)
	defer log.SetOutput(previous)
	synctest.Test(t, func(t *testing.T) {
		s, _ := setup(t)
		s.now = time.Now
		s.calendar.fixture = nil
		client := providerClient()
		client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
			return reply(403, `{"error":{"message":"private title","errors":[{"reason":"accessNotConfigured"}]}}`), nil
		})
		fetch := googleCalendar(client, testAccess, []string{"private-id"})
		ctx, cancel := context.WithCancel(t.Context())
		defer cancel()
		calls := 0
		go refresh(ctx, s, "calendar", &s.calendar, func(ctx context.Context, now time.Time) (agenda, error) {
			calls++
			if calls == 1 {
				return fetch(ctx, now)
			}
			return agenda{}, errors.New("private upstream error")
		})
		synctest.Wait()
		time.Sleep(time.Minute)
		synctest.Wait()
	})
	got := output.String()
	if strings.Contains(got, "private") || strings.Contains(got, "synthetic") {
		t.Fatal("leaked upstream details")
	}
	if !strings.Contains(got, "calendar refresh failed (HTTP 403, API disabled)") || !strings.Contains(got, "calendar refresh failed (unknown error)") {
		t.Fatal("missing sanitized failure reason", got)
	}
}

func TestProviderErrorPrivacy(t *testing.T) {
	for _, tc := range []struct {
		err  error
		want string
	}{
		{httpFailure(403, strings.NewReader(`{"error":{"details":[{"reason":"SERVICE_DISABLED"}]}}`)), "HTTP 403, API disabled"},
		{httpFailure(403, strings.NewReader(`{"error":{"errors":[{"reason":"private"}]}}`)), "HTTP 403"},
		{httpFailure(404, strings.NewReader("private")), "HTTP 404"},
		{tokenError(&oauth2.RetrieveError{ErrorCode: "invalid_grant", ErrorDescription: "private"}), "Google token refresh rejected, run -authorize-google"},
		{tokenError(&oauth2.RetrieveError{ErrorCode: "private", Response: reply(401, "private")}), "Google token refresh HTTP 401"},
		{connectionError(&net.DNSError{Name: "private"}), "DNS lookup failed"},
		{context.DeadlineExceeded, "timeout"},
	} {
		if failureReason(tc.err) != tc.want {
			t.Errorf("expected diagnostic %q", tc.want)
		}
	}
}
