#include "snapshot.h"
#include "navigation.h"
#include "cache.h"
#include "api.h"
#include <unity.h>
#include <filesystem>
#include <fstream>
#include <cstdio>

using namespace mono;
void setUp() {}
void tearDown() {}

static std::string readBody(const std::string& path) {
    std::ifstream file("../protocol/v1/" + path);
    return {std::istreambuf_iterator<char>(file), {}};
}

void contract() {
    for (std::string dir : {"examples", "invalid"}) {
        int count = 0;
        for (auto& f : std::filesystem::directory_iterator("../protocol/v1/" + dir)) {
            std::string name = f.path().filename();
            auto type = name.substr(0, name.find('.'));
            if (type != "dashboard" && type != "agenda" && type != "hourly") continue;
            auto body = readBody(dir + "/" + name);
            Dashboard d;
            Page p;
            size_t peak = 0;
            bool ok = type == "dashboard" ? decodeDashboard(body, d, &peak) :
                decodePage(type == "agenda" ? Source::Agenda : Source::Hourly, body, p, &peak);
            TEST_ASSERT_EQUAL_MESSAGE(dir == "examples", ok, name.c_str());
            ++count;
        }
        TEST_ASSERT_GREATER_THAN(0, count);
    }
}

void bounds() {
    Dashboard d;
    auto body = readBody("examples/dashboard.json");
    body.resize(2048, ' ');
    TEST_ASSERT_TRUE(decodeDashboard(body, d));
    TEST_ASSERT_FALSE(decodeDashboard(body + " ", d));
    TEST_ASSERT_FALSE(decodeDashboard("{}junk", d));
    auto malformed = body;
    malformed[malformed.find("Overnight")] = char(0xff);
    TEST_ASSERT_FALSE(decodeDashboard(malformed, d));
    TEST_ASSERT_FALSE(decodeDashboard(readBody("examples/dashboard.json") + "{}", d));
    TEST_ASSERT_EQUAL_STRING("Overnight", d.current.title.c_str());
    TEST_ASSERT_TRUE(d.current.active(d.now.instant));
    Page p;
    TEST_ASSERT_TRUE(decodePage(Source::Hourly, readBody("examples/hourly.json"), p));
    TEST_ASSERT_EQUAL_INT(3600, p.hours[1].time.instant - p.hours[0].time.instant);
    TEST_ASSERT_TRUE(decodePage(Source::Agenda, readBody("examples/agenda.stale.json"), p));
    TEST_ASSERT_EQUAL_STRING("page_2", p.cursor.c_str());
    TEST_ASSERT_EQUAL_INT(4, p.count());
}

void fullPage() {
    std::string body = R"({"status":"fresh","updatedAt":"2026-03-29T02:05:00Z","date":"2026-03-29","allDay":[)";
    for (int i = 0; i < 8; ++i)
        body += std::string(i ? ",\"" : "\"") + std::string(96, 'a'+i) + "\"";
    body += "],\"events\":[";
    for (int i = 0; i < 8; ++i) {
        if (i) body += ",";
        body += "{\"title\":\"" + std::string(96, 'A'+i) +
                R"(","start":"2026-03-29T09:00:00Z","end":"2026-03-29T10:00:00Z"})";
    }
    body += "]}";
    body.resize(4096, ' ');
    Page p;
    size_t peak;
    TEST_ASSERT_TRUE(decodePage(Source::Agenda, body, p, &peak));
    TEST_ASSERT_EQUAL_INT(16, p.count());
    std::printf("Agenda JSON peak %zu bytes\n", peak);
    TEST_ASSERT_FALSE(decodePage(Source::Agenda, body+" ", p));
}

void dashboardCache() {
    Cache cache;
    TEST_ASSERT_FALSE(cache.update("bad", 0));
    TEST_ASSERT_TRUE(cache.today.calendar.status == Status::Unavailable);
    TEST_ASSERT_TRUE(cache.update(readBody("examples/dashboard.json"), 0));
    TEST_ASSERT_EQUAL_STRING("Overnight", cache.upcoming()->title.c_str());
    TEST_ASSERT_TRUE(cache.update(readBody("examples/dashboard.extended.json"), 0));
    TEST_ASSERT_TRUE(cache.today.calendar.status == Status::Stale);
    TEST_ASSERT_TRUE(cache.today.weather.status == Status::Fresh);
    TEST_ASSERT_FALSE(cache.update("bad", 100));
    TEST_ASSERT_TRUE(cache.today.weather.status == Status::Stale);
    cache.tick(3600000);
    TEST_ASSERT_EQUAL_STRING("Reunião São João", cache.upcoming()->title.c_str());
    TEST_ASSERT_TRUE(decodePage(Source::Agenda, readBody("examples/agenda.json"), cache.agenda));
    cache.tick(8*3600000);
    TEST_ASSERT_EQUAL_STRING("Workshop", cache.upcoming()->title.c_str());
    cache.tick(86400000);
    TEST_ASSERT_EQUAL_INT(0, cache.agenda.count());
    TEST_ASSERT_TRUE(cache.today.calendar.status == Status::Unavailable);
    TEST_ASSERT_NULL(cache.upcoming());
}

void mornings() {
    Cache cache;
    auto body = readBody("examples/dashboard.json");
    body.replace(body.find("2026-03-29T02:10:00+01:00"), 25, "2026-10-24T06:00:00+01:00");
    TEST_ASSERT_TRUE(cache.update(body, 0));
    TEST_ASSERT_EQUAL_UINT64(25*3600000, cache.untilMorning(0));
    body.replace(body.find("2026-10-24T06:00:00+01:00"), 25, "2026-03-28T06:00:00+00:00");
    body.replace(body.find("2026-10-25T01:00:00+00:00"), 25, "2026-03-29T02:00:00+01:00");
    TEST_ASSERT_TRUE(cache.update(body, 0));
    TEST_ASSERT_EQUAL_UINT64(23*3600000, cache.untilMorning(0));
}

void pagination() {
    Snapshot snapshot;
    auto first = readBody("examples/agenda.stale.json");
    TEST_ASSERT_TRUE(snapshot.append(Source::Agenda, first));
    TEST_ASSERT_EQUAL_STRING("page_2", snapshot.cursor().c_str());
    TEST_ASSERT_FALSE(snapshot.append(Source::Agenda, first));
    TEST_ASSERT_FALSE(snapshot.append(Source::Agenda, readBody("examples/agenda.json")));
    auto second = R"({"status":"stale","updatedAt":"2026-03-29T00:00:00Z","date":"2026-03-29","allDay":["Fair"],"events":[]})";
    TEST_ASSERT_TRUE(snapshot.append(Source::Agenda, second));
    TEST_ASSERT_TRUE(snapshot.cursor().empty());
    TEST_ASSERT_EQUAL_INT(5, snapshot.take().count());
    Navigation nav;
    nav.setRows(24, 0);
    nav.press(Button::Power, 0, {});
    for (int i = 0; i < 30; ++i) nav.press(Button::Down, 2000+i, {});
    TEST_ASSERT_EQUAL_INT(20, nav.view().offset);
    nav.setRows(2, 0);
    TEST_ASSERT_EQUAL_INT(0, nav.view().offset);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(dashboardCache);
    RUN_TEST(mornings);
    RUN_TEST(pagination);
    RUN_TEST(contract);
    RUN_TEST(bounds);
    RUN_TEST(fullPage);
    return UNITY_END();
}
