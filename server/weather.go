package main

import (
	"context"
	"math"
	"net/http"
	"net/url"
	"strconv"
	"time"
)

func openMeteo(client *http.Client, latitude, longitude float64) (provider[forecast], error) {
	if !(latitude >= -90 && latitude <= 90 && longitude >= -180 && longitude <= 180) {
		return nil, providerError("invalid weather coordinates")
	}
	return func(ctx context.Context, now time.Time) (forecast, error) {
		q := url.Values{
			"latitude":      {strconv.FormatFloat(latitude, 'f', -1, 64)},
			"longitude":     {strconv.FormatFloat(longitude, 'f', -1, 64)},
			"timezone":      {now.Location().String()},
			"timeformat":    {"unixtime"},
			"forecast_days": {"2"},
			"hourly":        {"weather_code,temperature_2m,precipitation_probability"},
			"daily":         {"weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max,sunrise,sunset"},
		}
		var response meteoResponse
		if err := getJSON(ctx, client, "https://api.open-meteo.com/v1/forecast?"+q.Encode(), "", &response); err != nil {
			return forecast{}, err
		}
		return response.forecast(now)
	}, nil
}

type meteoResponse struct {
	Daily struct {
		Low     []*float64 `json:"temperature_2m_min"`
		High    []*float64 `json:"temperature_2m_max"`
		Code    []*int     `json:"weather_code"`
		Rain    []*int     `json:"precipitation_probability_max"`
		Sunrise []int64    `json:"sunrise"`
		Sunset  []int64    `json:"sunset"`
	}
	Hourly struct {
		Time []int64
		Temp []*float64 `json:"temperature_2m"`
		Code []*int     `json:"weather_code"`
		Rain []*int     `json:"precipitation_probability"`
	}
}

func condition(code int) string {
	switch code {
	case 0, 1:
		return "clear"
	case 2:
		return "partly_cloudy"
	case 3:
		return "cloudy"
	case 45, 48:
		return "fog"
	case 51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 80, 81, 82:
		return "rain"
	case 71, 73, 75, 77, 85, 86:
		return "snow"
	case 95, 96, 99:
		return "storm"
	default:
		return "unknown"
	}
}

func validTemp(v *float64) bool { return v != nil && *v >= -100 && *v <= 100 }
func validRain(v *int) bool     { return v != nil && *v >= 0 && *v <= 100 }

func (r meteoResponse) forecast(now time.Time) (forecast, error) {
	d, h := r.Daily, r.Hourly
	if len(d.Low) == 0 || len(d.High) == 0 || len(d.Code) == 0 || len(d.Rain) == 0 || len(d.Sunrise) == 0 || len(d.Sunset) == 0 ||
		!validTemp(d.Low[0]) || !validTemp(d.High[0]) || *d.Low[0] > *d.High[0] || d.Code[0] == nil || !validRain(d.Rain[0]) {
		return forecast{}, providerError("invalid daily forecast")
	}
	sunrise := time.Unix(d.Sunrise[0], 0).In(now.Location())
	sunset := time.Unix(d.Sunset[0], 0).In(now.Location())
	if !sunrise.Before(sunset) || !localDay(sunrise).Equal(localDay(now)) || !localDay(sunset).Equal(localDay(now)) {
		return forecast{}, providerError("invalid sunrise or sunset")
	}
	f := forecast{daily: daily{conditions{condition(*d.Code[0]), *d.Rain[0]}, int(math.Round(*d.Low[0])), int(math.Round(*d.High[0])), sunrise, sunset}}
	// Work in elapsed hours so repeated and skipped local hours survive DST.
	next := now.Truncate(time.Hour)
	for i, stamp := range h.Time {
		instant := time.Unix(stamp, 0).In(now.Location())
		if len(f.Hours) == 0 && instant.Before(next) {
			continue
		}
		if !instant.Equal(next) || i >= len(h.Temp) || i >= len(h.Code) || i >= len(h.Rain) ||
			!validTemp(h.Temp[i]) || h.Code[i] == nil || !validRain(h.Rain[i]) {
			return forecast{}, providerError("invalid hourly forecast")
		}
		f.Hours = append(f.Hours, hour{conditions{condition(*h.Code[i]), *h.Rain[i]}, instant, int(math.Round(*h.Temp[i]))})
		if len(f.Hours) == 24 {
			return f, nil
		}
		next = next.Add(time.Hour)
	}
	return forecast{}, providerError("incomplete hourly forecast")
}
