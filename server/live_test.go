package main

import (
	"context"
	"flag"
	"testing"
	"time"
)

var liveProvider = flag.String("live-provider", "", "opt in to google or open-meteo")

func TestLiveProvider(t *testing.T) {
	if *liveProvider == "" {
		t.Skip("requires explicit live provider selection")
	}
	zone, err := time.LoadLocation("Europe/Lisbon")
	if err != nil {
		t.Fatal(err)
	}
	now := time.Now().In(zone).Truncate(time.Second)
	ctx, cancel := context.WithTimeout(t.Context(), 15*time.Second)
	defer cancel()
	switch *liveProvider {
	case "google":
		fetch, err := configuredCalendar(providerClient())
		if err != nil {
			t.Fatal(err)
		}
		a, err := fetch(ctx, now)
		if err != nil {
			t.Fatalf("Google Calendar sync failed (%s)", failureReason(err))
		}
		if a.Date != now.Format(time.DateOnly) {
			t.Fatal("Google Calendar sync failed")
		}
	case "open-meteo":
		fetch, err := openMeteo(providerClient(), 38.7223, -9.1393)
		if err != nil {
			t.Fatal(err)
		}
		f, err := fetch(ctx, now)
		if err != nil {
			t.Fatalf("Open-Meteo sync failed (%s)", failureReason(err))
		}
		if len(f.Hours) != 24 {
			t.Fatal("Open-Meteo sync failed")
		}
	default:
		t.Fatal("select google or open-meteo")
	}
}
