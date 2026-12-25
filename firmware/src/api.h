#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mono {
enum class Source { Dashboard, Agenda, Hourly };
constexpr size_t limit(Source source) { return source == Source::Agenda ? 4096 : 2048; }

enum class Status { Unavailable, Stale, Fresh };
struct Stamp {
    int64_t instant = 0;
    int offset = 0;
    std::string local;
    std::string time() const { return local.empty() ? "" : local.substr(11, 5); }
};
struct State {
    Status status = Status::Unavailable;
    Stamp updated;
    void fail() { if (status == Status::Fresh) status = Status::Stale; }
};
struct Appointment {
    std::string title;
    Stamp start, end;
    bool active(int64_t now) const { return start.instant <= now && now < end.instant; }
};
struct Conditions {
    std::string condition;
    int rain = 0;
};
struct Dashboard {
    Stamp now, transition;
    std::string zone;
    State calendar, weather;
    Appointment current, next;
    Conditions sky;
    int low = 0, high = 0;
    Stamp sunrise, sunset;
};
struct Forecast : Conditions {
    Stamp time;
    int temp = 0;
};
struct Page : State {
    std::string date, cursor;
    std::vector<std::string> allDay;
    std::vector<Appointment> events;
    std::vector<Forecast> hours;
    int count() const { return allDay.size() + events.size() + hours.size(); }
};

bool decodeDashboard(const std::string& body, Dashboard& out, size_t* peak = nullptr);
bool decodePage(Source source, const std::string& body, Page& out, size_t* peak = nullptr);
}
