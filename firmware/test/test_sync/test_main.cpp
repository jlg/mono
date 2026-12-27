#include "application.h"
#include "frame.h"
#include <fstream>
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
    int posts = 0, cancellations = 0;
    bool posting = false;
    Response accepted{202, ""};
    std::string cursor;
    bool requestRefresh(Source target) override {
        ++posts;
        posting = true;
        source = target;
        return true;
    }
    bool start(Source next, const std::string& page) override {
        cursor = page;
        posting = false;
        ++requests;
        source = next;
        return true;
    }
    bool poll(Response& response) override {
        if (posting) response = accepted;
        else response = {200, source == Source::Dashboard ? dashboard : source == Source::Agenda ? agenda : hourly};
        return true;
    }
    void cancel() override { ++cancellations; }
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

void test_refresh_discards_previous_pages() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fixture.dashboard.replace(fixture.dashboard.find("stale"), 5, "fresh");
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.press(Button::Power, 0, {});
    fixture.agenda.replace(fixture.agenda.find("stale"), 5, "fresh");
    fixture.agenda.insert(fixture.agenda.find(']'), R"(,"B","C","D","E","F")");
    fetch(sync, nav, 0);
    nav.press(Button::Down, 1100, {});
    TEST_ASSERT_EQUAL(4, nav.view().offset);

    fetch(sync, nav, 60000); // Dashboard.
    fixture.agenda.insert(1, R"("nextCursor":"old",)");
    sync.poll(nav, 60000);
    sync.poll(nav, 60000);
    TEST_ASSERT_EQUAL_STRING("old", fixture.cursor.c_str());
    sync.poll(nav, 60001, true);
    TEST_ASSERT_EQUAL(1, fixture.cancellations);
    TEST_ASSERT_TRUE(fixture.posting && fixture.source == Source::Agenda);
    TEST_ASSERT_TRUE(nav.view().refreshing);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Fresh);
    auto revision = nav.view().revision;
    sync.poll(nav, 60002, true); // Accepted, no extra redraw.
    TEST_ASSERT_EQUAL(1, fixture.posts);
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Stale);

    fixture.agenda.replace(fixture.agenda.find("fresh"), 5, "stale");
    fetch(sync, nav, 61002);
    TEST_ASSERT_TRUE(fixture.cursor.empty());
    TEST_ASSERT_EQUAL(revision, nav.view().revision);
    TEST_ASSERT_EQUAL(4, nav.view().offset);
    TEST_ASSERT_EQUAL(6, sync.data.agenda.count());

    fixture.agenda.replace(fixture.agenda.find("stale"), 5, "fresh");
    fixture.agenda.replace(fixture.agenda.find("old"), 3, "new");
    sync.poll(nav, 63002);
    sync.poll(nav, 63002);
    TEST_ASSERT_TRUE(sync.busy() && nav.view().refreshing);
    TEST_ASSERT_EQUAL_STRING("new", fixture.cursor.c_str());
    TEST_ASSERT_EQUAL(6, sync.data.agenda.count());
    fixture.agenda = R"({"status":"fresh","updatedAt":"2026-03-29T01:05:00Z",
        "date":"2026-03-29","allDay":["G"],"events":[]})";
    sync.poll(nav, 63003);
    TEST_ASSERT_FALSE(nav.view().refreshing);
    TEST_ASSERT_EQUAL(7, sync.data.agenda.count());
    TEST_ASSERT_EQUAL(4, nav.view().offset);
    TEST_ASSERT_TRUE(sync.data.agenda.status == Status::Fresh);
}

void test_refresh_cancels_dashboard_and_accepts_empty_agenda() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    nav.press(Button::Power, 0, {});
    fetch(sync, nav, 0);
    sync.poll(nav, 10000);
    TEST_ASSERT_TRUE(fixture.source == Source::Dashboard);
    sync.poll(nav, 10001, true);
    TEST_ASSERT_EQUAL(1, fixture.cancellations);
    sync.poll(nav, 10002);
    fetch(sync, nav, 10003); // Only a new dashboard read is eligible.
    TEST_ASSERT_TRUE(nav.view().refreshing);
    TEST_ASSERT_EQUAL(1, sync.data.agenda.count());
    fixture.agenda = R"({"status":"fresh","updatedAt":"2026-03-29T01:05:00Z",
        "date":"2026-03-29","allDay":[],"events":[]})";
    fetch(sync, nav, 11002);
    TEST_ASSERT_FALSE(nav.view().refreshing);
    TEST_ASSERT_EQUAL(0, sync.data.agenda.count());
    TEST_ASSERT_NULL(sync.data.upcoming());
    nav.press(Button::Power, 11003, {});
    sync.poll(nav, 11003, true);
    TEST_ASSERT_EQUAL(1, fixture.posts);
}

void test_failed_post_marks_only_the_selected_provider_stale() {
    for (bool calendar : {false, true}) {
        Fixture fixture;
        std::ifstream file("../protocol/v1/examples/dashboard.json");
        fixture.dashboard.assign(std::istreambuf_iterator<char>(file), {});
        TEST_ASSERT_NOT_EQUAL(std::string::npos, fixture.dashboard.find("stale"));
        fixture.dashboard.replace(fixture.dashboard.find("stale"), 5, "fresh");
        auto& body = calendar ? fixture.agenda : fixture.hourly;
        body.replace(body.find("stale"), 5, "fresh");
        fixture.accepted = {calendar ? 503 : 0, ""};
        Sync sync(fixture);
        Navigation nav;
        fetch(sync, nav, 0);
        nav.press(Button::Power, 0, {});
        if (calendar) nav.press(Button::Power, 0, {});
        fetch(sync, nav, 0);
        const auto& detail = calendar ? sync.data.agenda : sync.data.hourly;
        const auto& today = sync.data.today;
        sync.poll(nav, 10, true);
        TEST_ASSERT_TRUE(detail.status == Status::Fresh);
        TEST_ASSERT_TRUE(today.calendar.status == Status::Fresh && today.weather.status == Status::Fresh);
        sync.poll(nav, 11);
        TEST_ASSERT_TRUE(detail.status == Status::Stale);
        TEST_ASSERT_EQUAL(1, detail.count());
        TEST_ASSERT_TRUE(today.calendar.status == (calendar ? Status::Stale : Status::Fresh));
        TEST_ASSERT_TRUE(today.weather.status == (calendar ? Status::Fresh : Status::Stale));
    }
}

void test_refresh_failure_and_timeout() {
    Fixture fixture;
    Sync sync(fixture);
    Navigation nav;
    fetch(sync, nav, 0);
    nav.press(Button::Power, 0, {});
    fixture.hourly.replace(fixture.hourly.find("stale"), 5, "fresh");
    fetch(sync, nav, 0);
    fixture.accepted = {0, ""};
    sync.poll(nav, 10, true);
    TEST_ASSERT_TRUE(nav.view().refreshing && fixture.source == Source::Hourly);
    sync.poll(nav, 11);
    TEST_ASSERT_FALSE(nav.view().refreshing);
    TEST_ASSERT_TRUE(sync.data.hourly.status == Status::Stale);
    TEST_ASSERT_EQUAL(1, sync.data.hourly.count());
    sync.poll(nav, 12, true);
    TEST_ASSERT_EQUAL(1, fixture.posts);

    fixture.accepted = {202, ""};
    sync.poll(nav, 2200, true);
    sync.poll(nav, 2201);
    auto fresh = fixture.hourly;
    fixture.hourly = R"({"status":"unavailable"})";
    fetch(sync, nav, 3201);
    TEST_ASSERT_TRUE(nav.view().refreshing);
    TEST_ASSERT_EQUAL(1, sync.data.hourly.count());
    fetch(sync, nav, 22201); // Deadline elapsed, dashboard due.
    TEST_ASSERT_FALSE(nav.view().refreshing);
    TEST_ASSERT_TRUE(sync.data.hourly.status == Status::Stale);
    fixture.hourly = fresh;
    fetch(sync, nav, 32201);
    fetch(sync, nav, 32201);
    TEST_ASSERT_TRUE(sync.data.hourly.status == Status::Fresh);
    TEST_ASSERT_EQUAL(2, fixture.posts);
}

void test_refresh_targets_visible_screen_and_stops_on_sleep() {
    Fixture fixture;
    Sync sync(fixture);
    Application app(&sync);
    static uint8_t pixels[frameBytes];
    app.update(0, {}, true);
    app.update(1, Button::Power);
    app.update(2, {}, true); // Weather is not visible yet.
    TEST_ASSERT_EQUAL(0, fixture.posts);
    TEST_ASSERT_TRUE(app.beginFrame(pixels, Theme::Swiss) && app.finishFrame());
    app.update(3, {}, true);
    TEST_ASSERT_TRUE(fixture.posting && fixture.source == Source::Hourly);
    app.update(4, Button::Power);
    TEST_ASSERT_FALSE(app.view().refreshing);
    TEST_ASSERT_TRUE(app.beginFrame(pixels, Theme::Swiss) && app.finishFrame());
    app.update(5, {}, true);
    TEST_ASSERT_TRUE(fixture.posting && fixture.source == Source::Agenda);
    app.update(600005, {}, true);
    TEST_ASSERT_TRUE(app.view().asleep);
    TEST_ASSERT_FALSE(sync.busy() || app.view().refreshing);
    app.update(600006, Button::Power);
    TEST_ASSERT_TRUE(fixture.source == Source::Dashboard && !fixture.posting);
    TEST_ASSERT_EQUAL(2, fixture.posts);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_refresh_discards_previous_pages);
    RUN_TEST(test_refresh_cancels_dashboard_and_accepts_empty_agenda);
    RUN_TEST(test_failed_post_marks_only_the_selected_provider_stale);
    RUN_TEST(test_refresh_failure_and_timeout);
    RUN_TEST(test_refresh_targets_visible_screen_and_stops_on_sleep);
    RUN_TEST(test_sleeping_resets);
    RUN_TEST(test_authoritative_agenda);
    RUN_TEST(test_forecast_expiry);
    RUN_TEST(test_unchanged_dashboard);
    RUN_TEST(test_hidden_rows_only_redraw_for_new_page);
    RUN_TEST(test_unchanged_agenda);
    RUN_TEST(test_unchanged_weather);
    return UNITY_END();
}
