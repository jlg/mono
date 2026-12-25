package main

import (
	"context"
	"net/http"
	"net/url"
	"strings"
	"time"
	"unicode"
)

type googleDate struct {
	Date, DateTime string
}

type googleEvent struct {
	Status, Summary string
	Start, End      googleDate
	Attendees       []struct {
		Self           bool
		ResponseStatus string
	}
}

func (e googleEvent) skip() bool {
	if e.Status == "cancelled" {
		return true
	}
	for _, guest := range e.Attendees {
		if guest.Self && guest.ResponseStatus == "declined" {
			return true
		}
	}
	return false
}

func (d googleDate) parse(zone *time.Location) (time.Time, error) {
	if d.Date != "" && d.DateTime == "" {
		return time.ParseInLocation(time.DateOnly, d.Date, zone)
	}
	if d.Date == "" {
		t, err := time.Parse(time.RFC3339, d.DateTime)
		return t.In(zone).Truncate(time.Second), err
	}
	return time.Time{}, providerError("ambiguous event date")
}

func googleAgenda(now time.Time, items []googleEvent) (agenda, error) {
	var allDay []string
	var events []appointment
	today := localDay(now)
	for _, e := range items {
		if e.skip() {
			continue
		}
		start, err1 := e.Start.parse(now.Location())
		end, err2 := e.End.parse(now.Location())
		if err1 != nil || err2 != nil || !start.Before(end) || (e.Start.Date == "") != (e.End.Date == "") {
			return agenda{}, providerError("invalid calendar interval")
		}
		name := strings.Join(strings.FieldsFunc(e.Summary, func(r rune) bool { return unicode.IsControl(r) || unicode.IsSpace(r) }), " ")
		if name == "" {
			name = "Busy"
		}
		if e.Start.Date != "" {
			if !today.Before(start) && today.Before(end) {
				allDay = append(allDay, name)
			}
		} else {
			events = append(events, appointment{name, start, end})
		}
	}
	a := forDay(now, allDay, events)
	// The device validates at most 16 pages. Check actual encoded sizes before publication.
	p := page{freshness: freshness{"fresh", &now}, agenda: &a}
	for range 16 {
		body, cursor := p.take(agendaLimit)
		if body == nil {
			break
		}
		if cursor == "" {
			return a, nil
		}
	}
	return agenda{}, providerError("agenda exceeds device snapshot limit")
}

func googleCalendar(client *http.Client, access func(context.Context) (string, error), ids []string) provider[agenda] {
	return func(ctx context.Context, now time.Time) (agenda, error) {
		token, err := access(ctx)
		if err != nil {
			return agenda{}, err
		}
		start := localDay(now)
		var items []googleEvent
		for _, id := range ids {
			endpoint := "https://www.googleapis.com/calendar/v3/calendars/" + url.PathEscape(id) + "/events?"
			query := url.Values{
				"timeMin":      {start.Format(time.RFC3339)},
				"timeMax":      {start.AddDate(0, 0, 1).Format(time.RFC3339)},
				"timeZone":     {now.Location().String()},
				"singleEvents": {"true"},
				"showDeleted":  {"false"},
				"fields":       {"nextPageToken,items(status,summary,start,end,attendees(self,responseStatus))"},
			}
			seen := map[string]bool{}
			for {
				var page struct {
					Items         []googleEvent
					NextPageToken string
				}
				if err := getJSON(ctx, client, endpoint+query.Encode(), token, &page); err != nil {
					return agenda{}, err
				}
				if page.Items == nil {
					return agenda{}, providerError("missing calendar items")
				}
				items = append(items, page.Items...)
				if page.NextPageToken == "" {
					break
				}
				if seen[page.NextPageToken] || len(seen) >= 15 {
					return agenda{}, providerError("invalid calendar pagination")
				}
				seen[page.NextPageToken] = true
				query.Set("pageToken", page.NextPageToken)
			}
		}
		return googleAgenda(now, items)
	}
}
