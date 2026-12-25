package main

import (
	"context"
	"crypto/rand"
	"encoding/json"
	"errors"
	"fmt"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"

	"golang.org/x/oauth2"
	"golang.org/x/oauth2/endpoints"
)

const googleTokenFile = "data/google-token.json"

func googleConfig(path string) (oauth2.Config, error) {
	var credentials struct {
		Installed struct {
			ID     string `json:"client_id"`
			Secret string `json:"client_secret"`
		}
	}
	b, err := os.ReadFile(path)
	if err != nil || json.Unmarshal(b, &credentials) != nil || credentials.Installed.ID == "" || credentials.Installed.Secret == "" {
		return oauth2.Config{}, errors.New("load Google desktop client credentials")
	}
	endpoint := endpoints.Google
	endpoint.AuthStyle = oauth2.AuthStyleInParams
	return oauth2.Config{
		ClientID: credentials.Installed.ID, ClientSecret: credentials.Installed.Secret,
		Endpoint: endpoint, Scopes: []string{"https://www.googleapis.com/auth/calendar.events.readonly"},
	}, nil
}

// Keep only the refresh token on disk. Replace it atomically on reauthorization.
func saveRefresh(path, refresh string) error {
	if refresh == "" {
		return errors.New("missing Google refresh token")
	}
	f, err := os.CreateTemp(filepath.Dir(path), ".google-*")
	if err != nil {
		return err
	}
	defer os.Remove(f.Name())
	err = json.NewEncoder(f).Encode(oauth2.Token{RefreshToken: refresh})
	closeErr := f.Close()
	if err != nil {
		return err
	}
	if closeErr != nil {
		return closeErr
	}
	return os.Rename(f.Name(), path)
}

func googleAccess(client *http.Client, config oauth2.Config, path string) (func(context.Context) (string, error), error) {
	var saved oauth2.Token
	b, err := os.ReadFile(path)
	if err != nil || json.Unmarshal(b, &saved) != nil || saved.RefreshToken == "" {
		return nil, errors.New("run -authorize-google to save a refresh token")
	}
	token := &oauth2.Token{RefreshToken: saved.RefreshToken}
	return func(ctx context.Context) (string, error) {
		ctx = context.WithValue(ctx, oauth2.HTTPClient, client)
		next, err := config.TokenSource(ctx, token).Token()
		if err != nil {
			return "", errors.New("Google token refresh failed")
		}
		if next.RefreshToken != token.RefreshToken {
			if err := saveRefresh(path, next.RefreshToken); err != nil {
				return "", errors.New("save rotated Google token")
			}
		}
		token = next
		return token.AccessToken, nil
	}, nil
}

func configuredCalendar(client *http.Client) (provider[agenda], error) {
	config, err := googleConfig("data/credentials.json")
	if err != nil {
		return nil, err
	}
	access, err := googleAccess(client, config, googleTokenFile)
	if err != nil {
		return nil, err
	}
	raw := os.Getenv("MONO_GOOGLE_CALENDARS")
	if raw == "" {
		raw = "primary"
	}
	ids := strings.Split(raw, ",")
	for i, id := range ids {
		ids[i] = strings.TrimSpace(id)
		if ids[i] == "" || ids[i] == "." || ids[i] == ".." {
			return nil, errors.New("invalid calendar ID")
		}
	}
	return googleCalendar(client, access, ids), nil
}

func googleCallback(state string, codes chan<- string) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Cache-Control", "no-store")
		w.Header().Set("Referrer-Policy", "no-referrer")
		q := r.URL.Query()
		if r.Method != "GET" || r.URL.Path != "/" || q.Get("state") != state {
			http.Error(w, "Invalid authorization response", 400)
			return
		}
		code := q.Get("code")
		if q.Has("error") {
			code = ""
		}
		select {
		case codes <- code:
			fmt.Fprintln(w, "Return to the terminal to check authorization.")
		default:
			http.Error(w, "Authorization already received", 409)
		}
	}
}

func authorizeGoogle(ctx context.Context, client *http.Client, config oauth2.Config, path string, show func(string)) error {
	listener, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		return err
	}
	config.RedirectURL = "http://" + listener.Addr().String() + "/"
	state, verifier := rand.Text(), oauth2.GenerateVerifier()
	codes := make(chan string, 1)
	callback := http.Server{Handler: googleCallback(state, codes), ReadTimeout: 5 * time.Second, WriteTimeout: 5 * time.Second}
	defer callback.Close()
	done := make(chan error, 1)
	go func() { done <- callback.Serve(listener) }()
	show(config.AuthCodeURL(state, oauth2.AccessTypeOffline, oauth2.SetAuthURLParam("prompt", "consent"), oauth2.S256ChallengeOption(verifier)))
	select {
	case <-ctx.Done():
		return ctx.Err()
	case err := <-done:
		return err
	case code := <-codes:
		if code == "" {
			return errors.New("Google authorization denied")
		}
		ctx = context.WithValue(ctx, oauth2.HTTPClient, client)
		token, err := config.Exchange(ctx, code, oauth2.VerifierOption(verifier))
		if err != nil {
			return errors.New("Google authorization exchange failed")
		}
		return saveRefresh(path, token.RefreshToken)
	}
}
