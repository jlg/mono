package main

import (
	"encoding/json"
	"io"
	"math"
	"net/http"
	"strings"
	"testing"
	"time"
)

type roundTrip func(*http.Request) (*http.Response, error)

func (fn roundTrip) RoundTrip(req *http.Request) (*http.Response, error) { return fn(req) }

func reply(status int, body string) *http.Response {
	return &http.Response{StatusCode: status, Body: io.NopCloser(strings.NewReader(body)), Header: http.Header{"Content-Type": {"application/json"}}}
}

func meteoSample(now time.Time) meteoResponse {
	var r meteoResponse
	d, h := &r.Daily, &r.Hourly
	d.Low, d.High = []*float64{new(-1.5)}, []*float64{new(18.6)}
	d.Code, d.Rain = []*int{new(63)}, []*int{new(75)}
	d.Sunrise = []int64{localDay(now).Add(7 * time.Hour).Unix()}
	d.Sunset = []int64{localDay(now).Add(18 * time.Hour).Unix()}
	for i := -1; i < 24; i++ {
		h.Time = append(h.Time, now.Truncate(time.Hour).Add(time.Duration(i)*time.Hour).Unix())
		h.Temp = append(h.Temp, new(11.5))
		h.Rain = append(h.Rain, new(27))
		h.Code = append(h.Code, new(2))
	}
	return r
}

func TestOpenMeteo(t *testing.T) {
	_, now := setup(t)
	for _, date := range []time.Time{localDay(*now), time.Date(2026, 10, 25, 0, 45, 0, 0, now.Location())} {
		client := providerClient()
		client.Transport = roundTrip(func(req *http.Request) (*http.Response, error) {
			q := req.URL.Query()
			if req.URL.Host != "api.open-meteo.com" || q.Get("timeformat") != "unixtime" || q.Get("timezone") != "Europe/Lisbon" || q.Get("longitude") != "-9.1" || q.Get("latitude") != "38.7" || req.Header.Get("Authorization") != "" {
				t.Fatal("weather request")
			}
			b, _ := json.Marshal(meteoSample(date))
			return reply(200, string(b)), nil
		})
		fetch, err := openMeteo(client, 38.7, -9.1)
		if err != nil {
			t.Fatal(err)
		}
		f, err := fetch(t.Context(), date)
		if err != nil || len(f.Hours) != 24 || f.Low != -2 || f.High != 19 || f.Condition != "rain" || f.Rain != 75 {
			t.Fatal("weather conversion", err)
		}
		for i, h := range f.Hours {
			if !h.Time.Equal(localDay(date).Add(time.Duration(i)*time.Hour)) || h.Temp != 12 || h.Rain != 27 || h.Condition != "partly_cloudy" {
				t.Fatal(i, h)
			}
		}
		if date.Month() == time.March && f.Hours[1].Time.Hour() != 2 || date.Month() == time.October && f.Hours[2].Time.Hour() != 1 {
			t.Fatal("DST conversion")
		}
	}
}

func TestBadWeather(t *testing.T) {
	_, now := setup(t)
	for _, change := range []func(*meteoResponse){
		func(r *meteoResponse) { r.Daily.Low = nil },
		func(r *meteoResponse) { r.Daily.Sunset[0] = 0 },
		func(r *meteoResponse) { r.Hourly.Time[5]++ },
		func(r *meteoResponse) { r.Hourly.Temp[1] = nil },
		func(r *meteoResponse) { r.Hourly.Code = nil },
		func(r *meteoResponse) { r.Hourly.Rain[2] = new(101) },
		func(r *meteoResponse) { r.Hourly.Time = r.Hourly.Time[:24] },
	} {
		r := meteoSample(*now)
		change(&r)
		if _, err := r.forecast(*now); err == nil {
			t.Fatal("accepted bad weather")
		}
	}
	if _, err := openMeteo(nil, math.NaN(), 0); err == nil || condition(123) != "unknown" {
		t.Fatal("weather validation")
	}
}

func TestProviderResponses(t *testing.T) {
	client := providerClient()
	for _, response := range []*http.Response{reply(429, ""), reply(200, "{}{}"), reply(200, "{}"+strings.Repeat(" ", 1<<20)), reply(302, "")} {
		calls := 0
		response.Header.Set("Location", "https://elsewhere.invalid/")
		client.Transport = roundTrip(func(*http.Request) (*http.Response, error) { calls++; return response, nil })
		if getJSON(t.Context(), client, "https://provider.invalid/", "", new(any)) == nil || calls != 1 {
			t.Fatal("bad provider response or redirect")
		}
	}
}
