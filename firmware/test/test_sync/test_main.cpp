#include "sync.h"
#include "frame.h"
#include <unity.h>

using namespace mono;

void setUp() {}
void tearDown() {}

static void fetch(Sync& sync, Navigation& nav, uint64_t now) {
    sync.poll(nav, now);
    sync.poll(nav, now);
    TEST_ASSERT_FALSE(sync.busy());
}

struct Fixture : Transport {
    std::string dashboard = R"({
        "clock":{"now":"2026-03-29T02:10:00+01:00","zone":"Europe/Lisbon","nextTransition":null},
        "calendar":{"status":"stale","updatedAt":"2026-03-29T01:00:00Z","current":null,
            "next":{"title":"Meeting","start":"2026-03-29T02:10:30+01:00","end":"2026-03-29T03:00:00+01:00"}},
        "weather":{"status":"unavailable"}})";
    std::string agenda = R"({"status":"stale","updatedAt":"2026-03-29T01:05:00Z",
        "date":"2026-03-29","allDay":["Fair"],"events":[]})";
    std::string hourly = R"({"status":"stale","updatedAt":"2026-03-29T01:00:00Z","hours":[
        {"time":"2026-03-29T01:00:00+01:00","temp":10,"condition":"fog","rain":5},
        {"time":"2026-03-29T02:00:00+01:00","temp":12,"condition":"rain","rain":70}]})";
    Source source{};
    int requests = 0;
    bool start(Source next, const std::string&) override {
        ++requests;
        source = next;
        return true;
    }
    bool poll(Response& response) override {
        response = {200, source == Source::Dashboard ? dashboard : source == Source::Agenda ? agenda : hourly};
        return true;
    }
    void cancel() override {}
};

void test_sleeping_resets() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.tick(600000);
    sync.poll(nav, 600000);
    nav.tick(3600000);
    sync.poll(nav, 3600000);
    TEST_ASSERT_TRUE(nav.view().asleep && nav.view().screen == Screen::Today);
    TEST_ASSERT_EQUAL_STRING("03:10", sync.data.time.c_str());
    TEST_ASSERT_NULL(sync.data.upcoming());
    auto revision = nav.view().revision;
    nav.tick(3700000);
    sync.poll(nav, 3700000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    nav.tick(100200000, true);
    sync.poll(nav, 100200000);
    TEST_ASSERT_EQUAL_STRING("06:00", sync.data.time.c_str());
    TEST_ASSERT_TRUE(sync.data.today.calendar.status == Status::Unavailable);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    TEST_ASSERT_EQUAL(1, fixture.requests);
}

void test_authoritative_agenda() {
    Fixture fixture;
    Cache data;
    TEST_ASSERT_TRUE(data.update(fixture.dashboard, 0));
    TEST_ASSERT_NOT_NULL(data.upcoming());
    TEST_ASSERT_TRUE(decodePage(Source::Agenda, fixture.agenda, data.agenda));
    TEST_ASSERT_NULL(data.upcoming());
    TEST_ASSERT_TRUE(data.calendarStatus() == Status::Stale);
    Cache empty = data;
    empty.agenda = {};
    empty.today.next = {};
    static uint8_t expected[frameBytes], actual[frameBytes];
    for (auto theme : {Theme::Swiss, Theme::Retro}) {
        drawView(expected, {}, theme, empty);
        drawView(actual, {}, theme, data);
        TEST_ASSERT_EQUAL_MEMORY(expected, actual, frameBytes);
    }
    auto past = data.today.next;
    past.end.instant = data.instant;
    data.agenda.events.push_back(past);
    TEST_ASSERT_NULL(data.upcoming());
    data.agenda.updated.instant = data.today.calendar.updated.instant - 1;
    TEST_ASSERT_NOT_NULL(data.upcoming());
}

void test_forecast_expiry() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    fixture.hourly.clear(); // Simulate a failed refresh during expiry.
    auto& p = sync.data.hourly;
    p.status = Status::Stale;
    for (int i = 0; i < 10; ++i) {
        auto& h = p.hours.emplace_back();
        h.time.instant = sync.data.instant - 3599 + i*3600;
    }
    nav.press(Button::Power, 0, {});
    nav.setRows(10, 0);
    nav.press(Button::Down, 1000, {});
    nav.press(Button::Down, 1000, {});
    auto revision = nav.view().revision;
    sync.poll(nav, 1000);
    TEST_ASSERT_EQUAL_INT(9, p.count());
    TEST_ASSERT_EQUAL_INT(4, nav.view().offset);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    revision = nav.view().revision;
    sync.poll(nav, 7201000);
    TEST_ASSERT_EQUAL_INT(7, p.count());
    TEST_ASSERT_EQUAL_INT(0, nav.view().offset);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    sync.data.tick(36000000);
    TEST_ASSERT_TRUE(p.hours.empty() && p.status == Status::Unavailable);
}

void test_unchanged_dashboard() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    auto revision = nav.view().revision;
    fetch(sync, nav, 10000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    sync.poll(nav, 40000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
}

void test_unchanged_weather() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    fetch(sync, nav, 0);
    TEST_ASSERT_EQUAL(1, sync.data.hourly.count());
    auto revision = nav.view().revision;
    fetch(sync, nav, 10000);
    fetch(sync, nav, 10000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    fixture.hourly.replace(fixture.hourly.find("stale"), 5, "fresh");
    fetch(sync, nav, 20000);
    fetch(sync, nav, 20000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
}

void test_hidden_rows_only_redraw_for_new_page() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.press(Button::Power, 0, {});
    fixture.agenda.insert(fixture.agenda.find(']'), R"(,"B","C","D","E")");
    fetch(sync, nav, 0);
    auto revision = nav.view().revision;
    fixture.agenda.insert(fixture.agenda.find(']'), R"(,"F")");
    fetch(sync, nav, 10000);
    fetch(sync, nav, 10000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
    revision = nav.view().revision;
    fixture.agenda.insert(fixture.agenda.find(']'), R"(,"G")");
    fetch(sync, nav, 20000);
    fetch(sync, nav, 20000);
    TEST_ASSERT_EQUAL(7, sync.data.agenda.count());
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
}

void test_unchanged_agenda() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.press(Button::Power, 0, {});
    fetch(sync, nav, 0);
    auto revision = nav.view().revision;
    fetch(sync, nav, 10000);
    fetch(sync, nav, 10000);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    fixture.agenda.replace(fixture.agenda.find("Fair"), 4, "Book fair");
    fetch(sync, nav, 20000);
    fetch(sync, nav, 20000);
    TEST_ASSERT_GREATER_THAN(revision, nav.view().revision);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sleeping_resets);
    RUN_TEST(test_authoritative_agenda);
    RUN_TEST(test_forecast_expiry);
    RUN_TEST(test_unchanged_dashboard);
    RUN_TEST(test_hidden_rows_only_redraw_for_new_page);
    RUN_TEST(test_unchanged_agenda);
    RUN_TEST(test_unchanged_weather);
    return UNITY_END();
}
