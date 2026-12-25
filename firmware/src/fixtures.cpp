#include "fixtures.h"

namespace mono {
namespace {
Stamp stamp(const char* time) {
    constexpr int64_t midnight = 1798070400; // 2026-12-24 in Lisbon (UTC).
    int hour = 10*(time[0]-'0') + time[1]-'0';
    int minute = 10*(time[3]-'0') + time[4]-'0';
    return {midnight + hour*3600 + minute*60, 0, std::string("2026-12-24T") + time + ":00Z"};
}

Cache sampleDay() {
    Cache data;
    auto& day = data.today;
    day.now = stamp("09:00");
    day.zone = "Europe/Lisbon";
    day.calendar = day.weather = {Status::Fresh, day.now};
    day.sky = {"clear", 60};
    day.low = 12;
    day.high = 19;
    day.sunset = stamp("18:12");

    data.agenda.date = "2026-12-24";
    data.agenda.status = data.hourly.status = Status::Fresh;
    data.agenda.updated = data.hourly.updated = day.now;
    data.agenda.allDay = {"Book fair"};
    data.agenda.events = {
        {"Studio meeting", stamp("09:00"), stamp("10:00")},
        {"Coffee with Ana", stamp("10:30"), stamp("11:00")},
        {"Reunião de planeamento em São João da Madeira", stamp("11:15"), stamp("12:15")},
        {"Lunch", stamp("12:30"), stamp("13:30")},
        {"Workshop", stamp("14:00"), stamp("15:30")},
        {"Piano lesson", stamp("16:00"), stamp("17:00")},
        {"Dinner", stamp("18:30"), stamp("20:00")},
    };
    day.current = data.agenda.events[0];
    day.next = data.agenda.events[1];
    data.hourly.hours = {
        {{"clear", 0}, stamp("09:00"), 16},
        {{"clear", 0}, stamp("10:00"), 17},
        {{"cloudy", 10}, stamp("11:00"), 18},
        {{"cloudy", 20}, stamp("12:00"), 19},
        {{"rain", 60}, stamp("13:00"), 19},
        {{"rain", 50}, stamp("14:00"), 18},
        {{"cloudy", 20}, stamp("15:00"), 18},
        {{"clear", 0}, stamp("16:00"), 17},
        {{"clear", 0}, stamp("17:00"), 16},
        {{"clear", 0}, stamp("18:00"), 14},
    };
    data.tick(0);
    return data;
}
}

const Cache& fixtures() {
    static const Cache sample = sampleDay();
    return sample;
}
}
