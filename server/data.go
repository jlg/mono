package main

import (
	"cmp"
	"errors"
	"slices"
	"time"
)

type appointment struct {
	Title string    `json:"title"`
	Start time.Time `json:"start"`
	End   time.Time `json:"end"`
}
type agenda struct {
	Date   string        `json:"date"`
	AllDay []string      `json:"allDay"`
	Events []appointment `json:"events"`
}
type conditions struct {
	Condition string `json:"condition"`
	Rain      int    `json:"rain"`
}
type daily struct {
	conditions
	Low     int       `json:"low"`
	High    int       `json:"high"`
	Sunrise time.Time `json:"sunrise"`
	Sunset  time.Time `json:"sunset"`
}
type hour struct {
	conditions
	Time time.Time `json:"time"`
	Temp int       `json:"temp"`
}
type forecast struct {
	daily
	Hours []hour
}

// Fixture providers are synchronous and local. The caller serializes cache access.
type cache[T any] struct {
	fixture func(time.Time) (T, error)
	ttl     time.Duration
	updated time.Time
	value   T
	failed  bool
	pending bool
	wake    chan struct{}
}

type freshness struct {
	Status  string     `json:"status"`
	Updated *time.Time `json:"updatedAt,omitempty"`
}

func (c *cache[T]) record(now time.Time, value T, err error) {
	c.failed = err != nil
	if err == nil {
		c.updated, c.value = now, value
	}
}

func (c *cache[T]) usable(now time.Time) bool {
	return !c.updated.IsZero() && !now.Before(c.updated) && c.updated.Format(time.DateOnly) == now.Format(time.DateOnly)
}

func (c *cache[T]) read(now time.Time) (freshness, *T) {
	if c.fixture != nil && (c.pending || !c.usable(now) || now.Sub(c.updated) >= c.ttl || c.failed) {
		value, err := c.fixture(now)
		c.record(now, value, err)
		c.pending = false
	}
	if !c.usable(now) {
		return freshness{Status: "unavailable"}, nil
	}
	updated := c.updated
	status := "fresh"
	if c.pending || c.failed || now.Sub(updated) >= c.ttl {
		status = "stale"
	}
	value := c.value
	return freshness{status, &updated}, &value
}

func title(s string) string {
	runes := []rune(s)
	return string(runes[:min(len(runes), 96)])
}

func localDay(now time.Time) time.Time {
	return time.Date(now.Year(), now.Month(), now.Day(), 0, 0, 0, 0, now.Location())
}

func forDay(now time.Time, allDay []string, events []appointment) agenda {
	start := localDay(now)
	end := start.AddDate(0, 0, 1)
	a := agenda{start.Format(time.DateOnly), []string{}, []appointment{}}
	for _, s := range allDay {
		a.AllDay = append(a.AllDay, title(s))
	}
	for _, e := range events {
		if e.Start.Before(end) && e.End.After(start) {
			e.Title = title(e.Title)
			a.Events = append(a.Events, e)
		}
	}
	slices.SortFunc(a.Events, func(a, b appointment) int {
		return cmp.Or(a.Start.Compare(b.Start), a.End.Compare(b.End), cmp.Compare(a.Title, b.Title))
	})
	return a
}

type appointments struct {
	Current *appointment `json:"current"`
	Next    *appointment `json:"next"`
}

func (a *agenda) upcoming(now time.Time) *appointments {
	if a == nil {
		return nil
	}
	result := new(appointments)
	for i, e := range a.Events {
		if e.Start.After(now) {
			result.Next = &a.Events[i]
			break
		}
		if result.Current == nil && now.Before(e.End) {
			result.Current = &a.Events[i]
		}
	}
	return result
}

type clock struct {
	Now        time.Time `json:"now"`
	Zone       string    `json:"zone"`
	Transition *string   `json:"nextTransition"`
}

func localClock(now time.Time) clock {
	c := clock{Now: now, Zone: now.Location().String()}
	_, offset := now.Zone()
	for t := now; ; {
		_, end := t.ZoneBounds()
		if !end.After(t) {
			break
		}
		if _, next := end.Zone(); next != offset {
			stamp := end.Format("2006-01-02T15:04:05-07:00")
			c.Transition = &stamp
			break
		}
		t = end
	}
	return c
}

var errOffline = errors.New("fixture offline")

func fixtureCalendar(now time.Time) (agenda, error) {
	at := func(h, m int) time.Time {
		return time.Date(now.Year(), now.Month(), now.Day(), h, m, 0, 0, now.Location())
	}
	return forDay(now, []string{"Festival"}, []appointment{
		{"Overnight", at(-1, 0), at(3, 0)},
		{"Reunião São João", at(9, 0), at(10, 0)},
		{"Workshop", at(9, 30), at(10, 30)},
	}), nil
}

func fixtureWeather(now time.Time) (forecast, error) {
	at := func(h, m int) time.Time {
		return time.Date(now.Year(), now.Month(), now.Day(), h, m, 0, 0, now.Location())
	}
	f := forecast{daily: daily{conditions{"rain", 70}, 11, 18, at(7, 25), at(19, 55)}}
	start := now.Truncate(time.Hour)
	for i := range 24 {
		t := start.Add(time.Duration(i) * time.Hour)
		sky := conditions{"cloudy", 10}
		if t.Hour() < 6 {
			sky = conditions{"clear", 10}
		} else if t.Hour() > 15 {
			sky = f.conditions
		}
		f.Hours = append(f.Hours, hour{sky, t, 11 + t.Hour()%8})
	}
	return f, nil
}
