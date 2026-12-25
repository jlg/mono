package main

import (
	"crypto/rand"
	"encoding/json"
	"time"
)

type hourly struct {
	Hours []hour `json:"hours"`
}

type page struct {
	freshness
	*agenda
	*hourly
	Cursor string `json:"nextCursor,omitempty"`
}

// take removes a fitting prefix, including the encoded cursor.
// JSON escaping can increase the byte cost of even a short title.
func (p *page) take(limit int) (json.RawMessage, string) {
	var titles, events, hours int
	if p.agenda != nil {
		titles = min(8, len(p.AllDay))
		events = min(8, len(p.Events))
	}
	if p.hourly != nil {
		hours = min(12, len(p.Hours))
	}
	part := page{freshness: p.freshness}
	for {
		if p.agenda != nil {
			part.agenda = &agenda{p.Date, p.AllDay[:titles], p.Events[:events]}
			if titles < len(p.AllDay) || events < len(p.Events) {
				part.Cursor = rand.Text()
			}
		}
		if p.hourly != nil {
			part.hourly = &hourly{p.Hours[:hours]}
			if hours < len(p.Hours) {
				part.Cursor = rand.Text()
			}
		}
		body, err := json.Marshal(part)
		if err != nil {
			return nil, ""
		}
		if len(body) <= limit {
			if p.agenda != nil {
				p.agenda = &agenda{p.Date, p.AllDay[titles:], p.Events[events:]}
			}
			if p.hourly != nil {
				p.hourly = &hourly{p.Hours[hours:]}
			}
			return body, part.Cursor
		}
		if titles+events+hours <= 1 {
			return nil, ""
		}
		switch {
		case hours > 0:
			hours--
		case events >= titles:
			events--
		default:
			titles--
		}
	}
}

// Each server instance belongs to one device.
type snapshot struct {
	path    string
	expires time.Time
	pages   map[string]json.RawMessage
}

func (s *server) detail(path, cursor string, now time.Time, limit int) (int, any) {
	if cursor != "" {
		for _, snap := range s.snapshots {
			if snap.path == path && now.Before(snap.expires) {
				if body, ok := snap.pages[cursor]; ok {
					return 200, body
				}
			}
		}
		return 410, nil
	}
	var p page

	if path == agendaPath {

		p.freshness, p.agenda = s.calendar.read(now)
	} else {
		state, f := s.weather.read(now)
		p.freshness = state
		if f != nil {
			p.hourly = &hourly{f.Hours}
		}
	}
	first, cursor := p.take(limit)
	if first == nil {
		return 503, nil
	}
	if cursor != "" {
		// Finish the snapshot before giving the client its first cursor.
		pages := make(map[string]json.RawMessage)
		for cursor != "" {
			body, next := p.take(limit)
			if body == nil {
				return 503, nil
			}
			pages[cursor] = body
			cursor = next
		}
		if len(s.snapshots) >= 32 {
			s.snapshots = s.snapshots[1:]
		}
		s.snapshots = append(s.snapshots, snapshot{path, now.Add(5 * time.Minute), pages})
	}
	return 200, first
}
