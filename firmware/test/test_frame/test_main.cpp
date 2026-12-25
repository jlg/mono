#include "frame.h"
#include <unity.h>

void setUp() {}
void tearDown() {}

static uint8_t frame[mono::frameBytes];

void test_portrait_mapping() {
    frame[0] = 0x81;
    frame[mono::frameBytes - 1] = 0x01;
    TEST_ASSERT_TRUE(mono::isWhite(frame, 527, 0));
    TEST_ASSERT_FALSE(mono::isWhite(frame, 527, 1));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 527, 7));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 0, 791));
}

void test_startup_frame() {
    mono::drawStartup(frame);
    TEST_ASSERT_TRUE(mono::isWhite(frame, 0, 0));
    TEST_ASSERT_FALSE(mono::isWhite(frame, 64, 346));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 64, 446));
    TEST_ASSERT_FALSE(mono::isWhite(frame, 463, 366));
    TEST_ASSERT_TRUE(mono::isWhite(frame, 464, 366));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_portrait_mapping);
    RUN_TEST(test_startup_frame);
    return UNITY_END();
}
