#include "api.h"

#include <ArduinoJson.h>
#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <cstring>

namespace mono {
namespace {
using Value = JsonVariantConst;

// Track live JSON allocations separately from the input buffer and decoded model.
class Budget final : public ArduinoJson::Allocator {
    struct alignas(std::max_align_t) Block { size_t size; };
    size_t live = 0;
public:
    size_t peak = 0;
    void* allocate(size_t n) override { return reallocate(nullptr, n); }
    void* reallocate(void* ptr, size_t n) override {
        auto* old = ptr ? static_cast<Block*>(ptr) - 1 : nullptr;
        const size_t remaining = live - (old ? old->size : 0);
        if (n > 32768 - remaining) return nullptr;
        auto* block = static_cast<Block*>(std::realloc(old, sizeof(Block) + n));
        if (!block) return nullptr;
        block->size = n;
        live = remaining + n;
        peak = std::max(peak, live);
        return block + 1;
    }
    void deallocate(void* ptr) override {
        if (!ptr) return;
        auto* block = static_cast<Block*>(ptr) - 1;
        live -= block->size;
        std::free(block);
    }
};

bool digit(char c) { return c >= '0' && c <= '9'; }

// Reject invalid sequences before any string reaches the renderer.
bool utf8(const std::string& body) {
    size_t i = 0;
    while (i < body.size()) {
        unsigned char first = body[i++];
        if (first < 0x80) continue;
        if (first < 0xc2 || first > 0xf4) return false;
        size_t count = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        if (count > body.size() - i) return false;
        unsigned char second = body[i];
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) return false;
        for (size_t j = 0; j < count; ++j)
            if ((body[i++] & 0xc0) != 0x80) return false;
    }
    return true;
}

// ArduinoJson also accepts single quotes, unquoted keys and non-JSON numbers.
// Check token syntax and the end of the root object before deserialization.
bool tokens(const std::string& s) {
    size_t i = 0;
    int depth = 0;
    bool started = false;
    while (i < s.size()) {
        char c = s[i++];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        if (!depth && (started || c != '{')) return false;
        started = true;
        if (c == '{' || c == '[') ++depth;
        else if (c == '}' || c == ']') --depth;
        else if (c == ',' || c == ':') continue;
        else if (c == '"') {
            while (i < s.size() && s[i] != '"') {
                if (static_cast<unsigned char>(s[i]) < 32) return false;
                if (s[i++] == '\\') {
                    if (i == s.size() || !std::strchr("\"\\/bfnrtu", s[i])) return false;
                    ++i;
                }
            }
            if (i == s.size()) return false;
            ++i;
        } else {
            if (s.compare(i-1, 4, "true") == 0 || s.compare(i-1, 4, "null") == 0) i += 3;
            else if (s.compare(i-1, 5, "false") == 0) i += 4;
            else {
                if (c != '-') --i;
                if (!digit(s[i])) return false;
                if (s[i] == '0' && digit(s[i+1])) return false;
                while (digit(s[i])) ++i;
                if (s[i] == '.') {
                    if (!digit(s[++i])) return false;
                    while (digit(s[i])) ++i;
                }
                if (s[i] == 'e' || s[i] == 'E') {
                    ++i;
                    if (s[i] == '+' || s[i] == '-') ++i;
                    if (!digit(s[i])) return false;
                    while (digit(s[i])) ++i;
                }
            }
            while (i < s.size() && std::strchr(" \r\n\t", s[i])) ++i;
            if (i == s.size() || (s[i] != ',' && s[i] != ']' && s[i] != '}')) return false;
        }
    }
    return started && depth == 0;
}

bool parse(const std::string& body, Source source, JsonDocument& doc) {
    return body.size() <= limit(source) && utf8(body) && tokens(body) && !deserializeJson(doc, body);
}

bool label(Value v, std::string& out, size_t max = 96) {
    auto str = v.as<JsonString>();
    if (!str || !str.size() || str.size() != std::strlen(str.c_str())) return false;
    out = str.c_str();
    size_t count = 0;
    for (unsigned char c : out) if ((c & 0xc0) != 0x80) ++count;
    return count && count <= max;
}

int pairAt(const std::string& s, int i) {
    return (s[i]-'0')*10 + s[i+1]-'0';
}

bool date(const std::string& s, int64_t& days) {
    if (s.size() != 10) return false;
    for (int i = 0; i < 10; ++i)
        if ((i == 4 || i == 7) ? s[i] != '-' : !digit(s[i])) return false;
    int y = pairAt(s, 0)*100 + pairAt(s, 2), m = pairAt(s, 5), d = pairAt(s, 8);
    bool leap = y%4 == 0 && (y%100 != 0 || y%400 == 0);
    int lengths[] = {31, 28+leap, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (!y || !m || m > 12 || !d || d > lengths[m-1]) return false;
    --y;
    days = 365*y + y/4 - y/100 + y/400 + d - 1 - 719162; // Unix epoch
    for (int i = 0; i < m-1; ++i) days += lengths[i];
    return true;
}

bool stamp(Value v, Stamp& out) {
    auto& s = out.local;
    if (!label(v, s, 25) || (s.size() != 20 && s.size() != 25)) return false;
    int64_t days;
    if (!date(s.substr(0, 10), days) || s[10] != 'T' || s[13] != ':' || s[16] != ':') return false;
    auto valid = [&](int pos, int max) {
        return digit(s[pos]) && digit(s[pos+1]) && pairAt(s, pos) <= max;
    };
    if (!valid(11, 23) || !valid(14, 59) || !valid(17, 59)) return false;
    if (s.size() == 20) {
        if (s[19] != 'Z') return false;
    } else {
        if ((s[19] != '+' && s[19] != '-') || s[22] != ':' || !valid(20, 23) || !valid(23, 59)) return false;
        out.offset = (s[19] == '-' ? -1 : 1) * (pairAt(s, 20)*3600 + pairAt(s, 23)*60);
    }
    out.instant = days*86400 + pairAt(s, 11)*3600 + pairAt(s, 14)*60 + pairAt(s, 17) - out.offset;
    return true;
}

bool state(Value v, State& out, std::initializer_list<const char*> fields) {
    if (v["status"] == "unavailable") {
        for (auto key : fields) if (!v[key].isUnbound()) return false;
        return v["updatedAt"].isUnbound();
    }
    if (v["status"] == "stale") out.status = Status::Stale;
    else if (v["status"] == "fresh") out.status = Status::Fresh;
    else return false;
    return stamp(v["updatedAt"], out.updated);
}

bool event(Value v, Appointment& out) {
    return label(v["title"], out.title) && stamp(v["start"], out.start) &&
           stamp(v["end"], out.end) && out.start.instant < out.end.instant;
}

bool number(Value v, int& out, int min = -100) {
    return v.is<int>() && (out = v.as<int>()) >= min && out <= 100;
}

bool conditions(Value v, Conditions& out) {
    if (!number(v["rain"], out.rain, 0)) return false;
    for (auto name : {"clear","partly_cloudy","cloudy","fog","rain","snow","storm","unknown"}) {
        if (v["condition"] == name) {
            out.condition = name;
            return true;
        }
    }
    return false;
}

bool dashboard(Value v, Dashboard& d) {
    auto clock = v["clock"], c = v["calendar"], w = v["weather"];
    auto change = clock["nextTransition"];
    if (!stamp(clock["now"], d.now) || !label(clock["zone"], d.zone, 64) ||
        change.isUnbound() || (!change.isNull() && !stamp(change, d.transition))) return false;
    if (!state(c, d.calendar, {"current","next"}) ||
        !state(w, d.weather, {"low","high","sunrise","sunset","condition","rain"})) return false;
    if (d.calendar.status != Status::Unavailable) {
        if (c["current"].isUnbound() || c["next"].isUnbound() ||
            (!c["current"].isNull() && !event(c["current"], d.current)) ||
            (!c["next"].isNull() && !event(c["next"], d.next))) return false;
    }
    return d.weather.status == Status::Unavailable ||
           (conditions(w, d.sky) && number(w["low"], d.low) && number(w["high"], d.high) &&
            stamp(w["sunrise"], d.sunrise) && stamp(w["sunset"], d.sunset));
}

bool page(Value v, Source source, Page& p) {
    bool agenda = source == Source::Agenda;
    if (agenda ? !state(v, p, {"date","allDay","events","nextCursor"})
               : !state(v, p, {"hours","nextCursor"})) return false;
    if (p.status == Status::Unavailable) return true;
    if (!v["nextCursor"].isUnbound()) {
        if (!label(v["nextCursor"], p.cursor, 64) ||
            p.cursor.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != std::string::npos)
            return false;
    }
    if (agenda) {
        int64_t days;
        if (!label(v["date"], p.date, 10) || !date(p.date, days) ||
            !v["allDay"].is<JsonArrayConst>() || v["allDay"].size() > 8 ||
            !v["events"].is<JsonArrayConst>() || v["events"].size() > 8) return false;
        for (auto t : v["allDay"].as<JsonArrayConst>())
            if (!label(t, p.allDay.emplace_back())) return false;
        for (auto e : v["events"].as<JsonArrayConst>())
            if (!event(e, p.events.emplace_back())) return false;
    } else {
        if (!v["hours"].is<JsonArrayConst>() || v["hours"].size() > 12) return false;
        for (auto h : v["hours"].as<JsonArrayConst>()) {
            auto& item = p.hours.emplace_back();
            if (!stamp(h["time"], item.time) || !number(h["temp"], item.temp) || !conditions(h, item)) return false;
        }
    }
    return true;
}
}

bool decodeDashboard(const std::string& body, Dashboard& out, size_t* peak) {
    Budget budget;
    JsonDocument doc(&budget);
    Dashboard candidate;
    if (!parse(body, Source::Dashboard, doc) || !dashboard(doc.as<Value>(), candidate)) return false;
    if (peak) *peak = budget.peak;
    out = std::move(candidate);
    return true;
}

bool decodePage(Source source, const std::string& body, Page& out, size_t* peak) {
    Budget budget;
    JsonDocument doc(&budget);
    Page candidate;
    if (source == Source::Dashboard || !parse(body, source, doc) || !page(doc.as<Value>(), source, candidate)) return false;
    if (peak) *peak = budget.peak;
    out = std::move(candidate);
    return true;
}
}
