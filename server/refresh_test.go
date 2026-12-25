package main

import (
	"context"
	"sync/atomic"
	"testing"
	"testing/synctest"
	"time"
)

func TestLiveRefresh(t *testing.T) {
	synctest.Test(t, func(t *testing.T) {
		s, _ := setup(t)
		s.now = time.Now
		s.calendar.fixture = nil
		ctx, cancel := context.WithCancel(t.Context())
		defer cancel()
		var calls atomic.Int32
		fetch := func(ctx context.Context, now time.Time) (agenda, error) {
			switch calls.Add(1) {
			case 1:
				return fixtureCalendar(now)
			case 2, 4:
				<-ctx.Done()
				return agenda{}, ctx.Err()
			default:
				return forDay(now, nil, nil), nil
			}
		}
		go refresh(ctx, s, "calendar", &s.calendar, fetch)
		synctest.Wait()
		first := s.dashboard(s.now())
		if first.Calendar.Status != "fresh" || first.Calendar.Current == nil {
			t.Fatal("initial load")
		}
		time.Sleep(15 * time.Minute)
		synctest.Wait()
		request(t, s, configPath, "", 200)
		request(t, s, hourlyPath, "", 200)
		request(t, s, dashboardPath, "", 200)
		if s.dashboard(s.now()).Calendar.Status != "stale" || calls.Load() != 2 {
			t.Fatal("blocked refresh")
		}
		time.Sleep(15 * time.Second)
		synctest.Wait()
		d := s.dashboard(s.now())
		if d.Weather.Status != "fresh" || d.Calendar.Status != "stale" || !d.Calendar.Updated.Equal(*first.Calendar.Updated) {
			t.Fatal("timeout lost good data")
		}
		time.Sleep(time.Minute)
		synctest.Wait()
		if d := s.dashboard(s.now()); calls.Load() != 3 || d.Calendar.Status != "fresh" || d.Calendar.Current != nil {
			t.Fatal("empty recovery")
		}
		time.Sleep(15 * time.Minute)
		synctest.Wait()
		cancel()
		synctest.Wait()
		if calls.Load() != 4 || s.calendar.failed {
			t.Fatal("shutdown published a failure")
		}
	})
}

func TestMidnightRefresh(t *testing.T) {
	synctest.Test(t, func(t *testing.T) {
		s, now := setup(t)
		start := time.Date(2026, 10, 25, 23, 59, 50, 0, now.Location())
		base := time.Now()
		s.now = func() time.Time { return start.Add(time.Since(base)) }
		s.weather.fixture = nil
		ctx, cancel := context.WithCancel(t.Context())
		defer cancel()
		go refresh(ctx, s, "weather", &s.weather, func(ctx context.Context, now time.Time) (forecast, error) {
			if now.Day() != 25 {
				return forecast{}, errOffline
			}
			return fixtureWeather(now)
		})
		synctest.Wait()
		if s.dashboard(s.now()).Weather.Status != "fresh" {
			t.Fatal("initial weather")
		}
		time.Sleep(10 * time.Second)
		synctest.Wait()
		if !s.weather.failed || s.dashboard(s.now()).Weather.Status != "unavailable" {
			t.Fatal("yesterday's forecast")
		}
	})
}
