package main

import (
	"context"
	"net/http"
	"net/http/httptest"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"golang.org/x/oauth2"
)

func testConfig(t *testing.T) oauth2.Config {
	t.Helper()
	path := filepath.Join(t.TempDir(), "credentials.json")
	if err := os.WriteFile(path, []byte(`{"installed":{"client_id":"test","client_secret":"synthetic"}}`), 0600); err != nil {
		t.Fatal(err)
	}
	config, err := googleConfig(path)
	if err != nil {
		t.Fatal(err)
	}
	return config
}

func TestGoogleCallback(t *testing.T) {
	codes := make(chan string, 1)
	handler := googleCallback("expected", codes)
	for _, tc := range []struct {
		query  string
		status int
	}{
		{"?state=wrong&code=x", 400}, {"?state=expected&error=access_denied", 200}, {"?state=expected&code=x", 409},
	} {
		w := httptest.NewRecorder()
		handler(w, httptest.NewRequest("GET", "/"+tc.query, nil))
		if w.Code != tc.status {
			t.Fatal(w.Code)
		}
	}
	if <-codes != "" {
		t.Fatal("accepted denial")
	}
}

func TestGoogleRefresh(t *testing.T) {
	config := testConfig(t)
	path := filepath.Join(t.TempDir(), "token.json")
	client := providerClient()
	if _, err := googleAccess(client, config, path); err == nil {
		t.Fatal("missing token")
	}
	if err := saveRefresh(path, "synthetic"); err != nil {
		t.Fatal(err)
	}
	calls := 0
	client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
		calls++
		if req.URL.String() != config.Endpoint.TokenURL || req.FormValue("grant_type") != "refresh_token" || req.FormValue("refresh_token") != "synthetic" {
			t.Fatal("refresh request")
		}
		if calls == 1 {
			return reply(400, `{"error":"invalid_grant","error_description":"private"}`), nil
		}
		return reply(200, `{"access_token":"temporary","expires_in":3600,"refresh_token":"rotated"}`), nil
	})
	access, err := googleAccess(client, config, path)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := access(t.Context()); err == nil || strings.Contains(err.Error(), "private") {
		t.Fatal("refresh error")
	}
	for range 2 {
		if got, err := access(t.Context()); err != nil || got != "temporary" {
			t.Fatal("access token")
		}
	}
	info, err := os.Stat(path)
	if err != nil || info.Mode().Perm() != 0600 || calls != 2 {
		t.Fatal("token permissions or reuse")
	}
	data, err := os.ReadFile(path)
	if err != nil || !strings.Contains(string(data), "rotated") || strings.Contains(string(data), "temporary") {
		t.Fatal("token persistence")
	}
}

// Exercise the browser round trip with loopback only during the integration check.
func TestGoogleAuthorization(t *testing.T) {
	if os.Getenv("MONO_TEST_OAUTH") != "1" {
		t.Skip("requires loopback")
	}
	client := providerClient()
	var challenge string
	config := testConfig(t)
	client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
		if req.URL.String() != config.Endpoint.TokenURL || req.FormValue("code") != "synthetic" || challenge == "" || oauth2.S256ChallengeFromVerifier(req.FormValue("code_verifier")) != challenge {
			t.Fatal("authorization exchange")
		}
		return reply(200, `{"access_token":"temporary","refresh_token":"synthetic"}`), nil
	})
	ctx, cancel := context.WithTimeout(t.Context(), 5*time.Second)
	defer cancel()
	path := filepath.Join(t.TempDir(), "token.json")
	err := authorizeGoogle(ctx, client, config, path, func(link string) {
		u, err := url.Parse(link)
		if err != nil {
			t.Fatal("authorization URL")
		}
		q := u.Query()
		challenge = q.Get("code_challenge")
		if q.Get("scope") != "https://www.googleapis.com/auth/calendar.events.readonly" || q.Get("access_type") != "offline" || q.Get("state") == "" || q.Get("code_challenge_method") != "S256" {
			t.Fatal("consent request")
		}
		redirect := q.Get("redirect_uri")
		if !strings.HasPrefix(redirect, "http://127.0.0.1:") {
			t.Fatal("non-local callback")
		}
		resp, err := providerClient().Get(redirect + "?code=synthetic&state=" + url.QueryEscape(q.Get("state")))
		if err != nil || resp.StatusCode != 200 {
			t.Fatal("loopback callback")
		}
		resp.Body.Close()
	})
	if err != nil {
		t.Fatal(err)
	}
	if _, err := googleAccess(client, config, path); err != nil {
		t.Fatal(err)
	}
}
