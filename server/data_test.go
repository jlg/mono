package main

import (
	"testing"
	"time"
)

func TestCacheLifecycle(t *testing.T) {
	s, now := setup(t)
	first := s.dashboard(*now)
	if first.Calendar.Status != "fresh" || first.Weather.Status != "fresh" {
		t.Fatal("cold load")
	}
	offline(&s.calendar, *now, false)
	*now = now.Add(14 * time.Minute)
	cached := s.dashboard(*now)
	if cached.Calendar.Status != "fresh" || !cached.Calendar.Updated.Equal(*first.Calendar.Updated) {
		t.Fatal("refreshed too early")
	}
	*now = now.Add(time.Minute)
	stale := s.dashboard(*now)
	if stale.Calendar.Status != "stale" || !stale.Calendar.Updated.Equal(*first.Calendar.Updated) || stale.Calendar.Current.Title != "Overnight" || stale.Weather.Status != "fresh" {
		t.Fatal("expiry or independent failure")
	}
	*now = now.Add(time.Hour)
	later := s.dashboard(*now)
	if later.Calendar.Current != nil || later.Calendar.Next.Title != "Reunião São João" || !later.Weather.Updated.Equal(*now) {
		t.Fatal("did not advance cached events or refresh weather")
	}
	s.calendar.fixture = func(t time.Time) (agenda, error) { return forDay(t, nil, nil), nil }
	empty := s.dashboard(*now)
	if empty.Calendar.Status != "fresh" || empty.Calendar.Current != nil || empty.Calendar.Next != nil || !empty.Calendar.Updated.Equal(*now) {
		t.Fatal("recovery")
	}
	offline(&s.calendar, *now, false)
	*now = localDay(*now).AddDate(0, 0, 1)
	missing := s.dashboard(*now)
	if missing.Calendar.Status != "unavailable" || missing.Calendar.Updated != nil || missing.Calendar.appointments != nil {
		t.Fatal("yesterday's empty agenda leaked into today")
	}
}

func TestDayBoundaries(t *testing.T) {
	_, now := setup(t)
	for month, hours := range map[time.Month]int{time.March: 23, time.October: 25} {
		day := 29
		if month == time.October {
			day = 25
		}
		start := time.Date(2026, month, day, 0, 0, 0, 0, now.Location())
		end := start.Add(time.Duration(hours) * time.Hour)
		before := start.Add(-time.Hour)
		after := end.Add(time.Hour)
		a := forDay(start, nil, []appointment{
			{"tomorrow", end, after}, {"yesterday", before, start},
			{"last", end.Add(-time.Minute), after},
			{"long", start, end}, {"B", start, start.Add(time.Minute)}, {"A", start, start.Add(time.Minute)},
			{"overnight", before, start.Add(time.Second)},
		})
		if len(a.Events) != 5 || a.upcoming(start).Current.Title != "overnight" || a.upcoming(start.Add(time.Second)).Current.Title != "A" || a.upcoming(start.Add(time.Minute)).Current.Title != "long" || a.upcoming(start).Next.Title != "last" {
			t.Fatal(month, a)
		}
	}
	if c := localClock(localDay(*now)); c.Transition == nil || *c.Transition != "2026-03-29T02:00:00+01:00" {
		t.Fatal("spring transition")
	}
	if localClock(now.UTC()).Transition != nil {
		t.Fatal("unexpected UTC transition")
	}
}
