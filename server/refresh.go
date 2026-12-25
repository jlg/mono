package main

import (
	"context"
	"log"
	"time"
)

type provider[T any] func(context.Context, time.Time) (T, error)

// Run one worker per live source. Only publication needs the server lock.
func refresh[T any](ctx context.Context, s *server, name string, c *cache[T], fetch provider[T]) {
	manual := false
	for ctx.Err() == nil {
		// A timer and a manual request can become ready together.
		if !manual {
			select {
			case <-c.wake:
				manual = true
			default:
			}
		}
		start := s.now().Truncate(time.Second)
		attempt, cancel := context.WithTimeout(ctx, 15*time.Second)
		value, err := fetch(attempt, start)
		if err == nil {
			err = attempt.Err()
		}
		cancel()
		if ctx.Err() != nil {
			return
		}
		s.mu.Lock()
		// A request accepted during a scheduled fetch needs a subsequent attempt.
		if manual || !c.pending {
			c.record(start, value, err)
			c.pending = false
		}
		s.mu.Unlock()

		next := start.Add(c.ttl)
		if err != nil {
			// Provider errors can contain private URLs, bodies or tokens.
			log.Printf("%s refresh failed (%s)", name, failureReason(err))
			next = s.now().Add(time.Minute)
		}
		if midnight := localDay(start).AddDate(0, 0, 1); midnight.Before(next) {
			next = midnight
		}
		select {
		case <-ctx.Done():
			return
		case <-c.wake:
			manual = true
		case <-time.After(next.Sub(s.now())):
			manual = false
		}
	}
}
