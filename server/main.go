package main

import (
	"context"
	"errors"
	"flag"
	"fmt"
	"log"
	"net/http"
	"os"
	"os/signal"
	"sync"
	"syscall"
	"time"
)

func offline[T any](c *cache[T], now time.Time, stale bool) {
	if stale {
		c.read(now)
		c.failed = true
	}
	c.fixture = func(time.Time) (T, error) { var zero T; return zero, errOffline }
}

func run() error {
	cert := flag.String("cert", "data/cert.pem", "TLS certificate")
	key := flag.String("key", "data/server.key", "TLS private key")
	port := flag.Int("port", 8443, "loopback HTTPS port")
	authorize := flag.Bool("authorize-google", false, "authorize read-only Google Calendar access and exit")
	cal := flag.String("calendar", "fresh", "fresh, empty, stale, unavailable or google")
	weather := flag.String("weather", "fresh", "fresh, stale, unavailable or open-meteo")
	latitude := flag.Float64("latitude", 38.7223, "weather latitude")
	longitude := flag.Float64("longitude", -9.1393, "weather longitude")
	flag.Parse()
	if *authorize {
		config, err := googleConfig("data/credentials.json")
		if err != nil {
			return err
		}
		ctx, cancel := context.WithTimeout(context.Background(), 5*time.Minute)
		defer cancel()
		return authorizeGoogle(ctx, providerClient(), config, googleTokenFile, func(link string) { fmt.Println("Open this link on this computer", link) })
	}
	token := os.Getenv("MONO_DEVICE_KEY")
	if !tokenPattern.MatchString(token) {
		return errors.New("set MONO_DEVICE_KEY to a valid device token")
	}
	zone, err := time.LoadLocation("Europe/Lisbon")
	if err != nil {
		return fmt.Errorf("load Lisbon timezone: %w", err)
	}
	s := newServer(token, func() time.Time { return time.Now().In(zone) })
	now := s.now().Truncate(time.Second)
	var calendarSource provider[agenda]
	switch *cal {
	case "google":
		calendarSource, err = configuredCalendar(providerClient())
		if err != nil {
			return err
		}
		s.calendar.fixture = nil
	case "fresh":
	case "empty":
		s.calendar.fixture = func(t time.Time) (agenda, error) { return forDay(t, nil, nil), nil }
	case "stale", "unavailable":
		offline(&s.calendar, now, *cal == "stale")
	default:
		return errors.New("invalid calendar mode")
	}
	var weatherSource provider[forecast]
	switch *weather {
	case "open-meteo":
		weatherSource, err = openMeteo(providerClient(), *latitude, *longitude)
		if err != nil {
			return err
		}
		s.weather.fixture = nil
	case "fresh":
	case "stale", "unavailable":
		offline(&s.weather, now, *weather == "stale")
	default:
		return errors.New("invalid weather mode")
	}
	srv := &http.Server{
		Addr:         fmt.Sprintf("127.0.0.1:%d", *port),
		Handler:      s,
		ReadTimeout:  5 * time.Second,
		WriteTimeout: 5 * time.Second,
		IdleTimeout:  30 * time.Second,
	}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	var workers sync.WaitGroup
	defer workers.Wait()
	defer stop()
	if calendarSource != nil {
		workers.Go(func() { refresh(ctx, s, "calendar", &s.calendar, calendarSource) })
	}
	if weatherSource != nil {
		workers.Go(func() { refresh(ctx, s, "weather", &s.weather, weatherSource) })
	}
	result := make(chan error, 1)
	go func() { result <- srv.ListenAndServeTLS(*cert, *key) }()
	select {
	case err := <-result:
		return fmt.Errorf("serve HTTPS: %w", err)
	case <-ctx.Done():
		timeout, cancel := context.WithTimeout(context.Background(), 5*time.Second)
		defer cancel()
		return srv.Shutdown(timeout)
	}
}

func main() {
	if err := run(); err != nil {
		log.Fatal(err)
	}
}
