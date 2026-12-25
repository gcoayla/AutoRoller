#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "validation.h"

static int g_testsRun = 0;
static int g_failures = 0;

#define CHECK(expr) do {                                                     \
    ++g_testsRun;                                                            \
    if (!(expr)) {                                                           \
        ++g_failures;                                                        \
        std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #expr); \
    }                                                                        \
} while (0)

static void testConstantTimeEquals() {
    CHECK(validation::constantTimeEquals("abc", 3, "abc", 3));
    CHECK(validation::constantTimeEquals("", 0, "", 0));
    CHECK(validation::constantTimeEquals(nullptr, 0, nullptr, 0));
    CHECK(!validation::constantTimeEquals("abc", 3, "abd", 3));
    CHECK(!validation::constantTimeEquals("abc", 3, "xbc", 3));
    CHECK(!validation::constantTimeEquals("abc", 3, "ab", 2));
    CHECK(!validation::constantTimeEquals("ab", 2, "abc", 3));
    CHECK(!validation::constantTimeEquals("a", 1, "", 0));
}

static void testHostname() {
    CHECK(validation::isValidHostname("autoroller-1a2b"));
    CHECK(validation::isValidHostname("A1"));
    CHECK(validation::isValidHostname("12345678901234567890123456789012"));   // 32 chars
    CHECK(!validation::isValidHostname("123456789012345678901234567890123")); // 33 chars
    CHECK(!validation::isValidHostname(""));
    CHECK(!validation::isValidHostname(nullptr));
    CHECK(!validation::isValidHostname("-leading"));
    CHECK(!validation::isValidHostname("trailing-"));
    CHECK(!validation::isValidHostname("has space"));
    CHECK(!validation::isValidHostname("bad.dot"));
    CHECK(!validation::isValidHostname("bad_under"));
    CHECK(!validation::isValidHostname("bad/slash"));
}

static void testMqttBaseTopic() {
    CHECK(validation::isValidMqttBaseTopic("autoroller"));
    CHECK(validation::isValidMqttBaseTopic("home/living-room/blinds"));
    std::string max64(64, 'a');
    std::string over65(65, 'a');
    CHECK(validation::isValidMqttBaseTopic(max64.c_str()));
    CHECK(!validation::isValidMqttBaseTopic(over65.c_str()));
    CHECK(!validation::isValidMqttBaseTopic(""));
    CHECK(!validation::isValidMqttBaseTopic(nullptr));
    CHECK(!validation::isValidMqttBaseTopic("/leading"));
    CHECK(!validation::isValidMqttBaseTopic("trailing/"));
    CHECK(!validation::isValidMqttBaseTopic("bad/+/wild"));
    CHECK(!validation::isValidMqttBaseTopic("bad/#"));
    CHECK(!validation::isValidMqttBaseTopic("bad space"));
    CHECK(!validation::isValidMqttBaseTopic("bad\ntopic"));
    CHECK(!validation::isValidMqttBaseTopic("bad\x01topic"));
}

static void testMqttPortAndBlePasskey() {
    CHECK(validation::isValidMqttPort(1));
    CHECK(validation::isValidMqttPort(1883));
    CHECK(validation::isValidMqttPort(8883));
    CHECK(validation::isValidMqttPort(65535));
    CHECK(!validation::isValidMqttPort(0));
    CHECK(!validation::isValidMqttPort(-1));
    CHECK(!validation::isValidMqttPort(65536));

    CHECK(validation::isValidBlePasskey(0));
    CHECK(validation::isValidBlePasskey(100000));
    CHECK(validation::isValidBlePasskey(482910));
    CHECK(validation::isValidBlePasskey(999999));
    CHECK(!validation::isValidBlePasskey(1));
    CHECK(!validation::isValidBlePasskey(99999));
    CHECK(!validation::isValidBlePasskey(1000000));
}

static void testParseStrictInt() {
    int32_t out = -999;
    CHECK(validation::parseStrictInt("0", out) && out == 0);
    CHECK(validation::parseStrictInt("42", out) && out == 42);
    CHECK(validation::parseStrictInt("+7", out) && out == 7);
    CHECK(validation::parseStrictInt("-10", out) && out == -10);
    CHECK(validation::parseStrictInt("2147483647", out) && out == INT32_MAX);
    CHECK(validation::parseStrictInt("-2147483648", out) && out == INT32_MIN);

    CHECK(!validation::parseStrictInt("2147483648", out));
    CHECK(!validation::parseStrictInt("-2147483649", out));
    CHECK(!validation::parseStrictInt(nullptr, out));
    CHECK(!validation::parseStrictInt("", out));
    CHECK(!validation::parseStrictInt(" ", out));
    CHECK(!validation::parseStrictInt("abc", out));
    CHECK(!validation::parseStrictInt("stop", out));
    CHECK(!validation::parseStrictInt("12abc", out));
    CHECK(!validation::parseStrictInt(" 12", out));
    CHECK(!validation::parseStrictInt("12 ", out));
    CHECK(!validation::parseStrictInt("12\n", out));
    CHECK(!validation::parseStrictInt("+", out));
    CHECK(!validation::parseStrictInt("-", out));
    CHECK(!validation::parseStrictInt("1.5", out));
}

static void testUtf8Truncate() {
    char buf[16];
    // Plain ASCII truncation
    validation::utf8Truncate(buf, 6, "abcdefghij");
    CHECK(std::strcmp(buf, "abcde") == 0);

    // 2-byte UTF-8: "Salón" = S(1) a(1) l(1) ó(2) n(1) = 6 bytes
    validation::utf8Truncate(buf, 5, "Sal\xC3\xB3n");
    CHECK(std::strcmp(buf, "Sal") == 0);  // must NOT split 'ó'
    validation::utf8Truncate(buf, 6, "Sal\xC3\xB3n");
    CHECK(std::strcmp(buf, "Sal\xC3\xB3") == 0);

    // 3-byte UTF-8: "€" = E2 82 AC
    validation::utf8Truncate(buf, 4, "a\xE2\x82\xAC");
    CHECK(std::strcmp(buf, "a") == 0);
    validation::utf8Truncate(buf, 5, "a\xE2\x82\xAC");
    CHECK(std::strcmp(buf, "a\xE2\x82\xAC") == 0);

    // 4-byte UTF-8 emoji: "😀" = F0 9F 98 80
    validation::utf8Truncate(buf, 5, "X\xF0\x9F\x98\x80Y");
    CHECK(std::strcmp(buf, "X") == 0);
    validation::utf8Truncate(buf, 6, "X\xF0\x9F\x98\x80Y");
    CHECK(std::strcmp(buf, "X\xF0\x9F\x98\x80") == 0);

    // Edge cases
    validation::utf8Truncate(buf, 1, "hello");
    CHECK(buf[0] == '\0');
    validation::utf8Truncate(buf, 16, nullptr);
    CHECK(buf[0] == '\0');

    // Invalid continuation byte skipped cleanly
    validation::utf8Truncate(buf, 16, "a\x80" "b");
    CHECK(std::strcmp(buf, "ab") == 0);
}

static void testLimitsAndSchedule() {
    CHECK(validation::isValidLimits(0, 100));
    CHECK(validation::isValidLimits(10, 90));
    CHECK(!validation::isValidLimits(50, 50));
    CHECK(!validation::isValidLimits(80, 20));
    CHECK(!validation::isValidLimits(0, 101));

    auto l1 = validation::clampLimits(80, 20);
    CHECK(l1.open == 0 && l1.close == 100);
    auto l2 = validation::clampLimits(15, 85);
    CHECK(l2.open == 15 && l2.close == 85);
    auto l3 = validation::clampLimits(10, 120);
    CHECK(l3.open == 10 && l3.close == 100);

    CHECK(validation::clampPercentToLimits(5, 10, 90) == 10);
    CHECK(validation::clampPercentToLimits(95, 10, 90) == 90);
    CHECK(validation::clampPercentToLimits(50, 10, 90) == 50);
    CHECK(validation::clampPercentToLimits(150, 0, 100) == 100);

    CHECK(validation::isValidSchedule(0, 0, 0x7F, 0));
    CHECK(validation::isValidSchedule(23, 59, 0x01, 100));
    CHECK(!validation::isValidSchedule(24, 0, 0x7F, 50));
    CHECK(!validation::isValidSchedule(12, 60, 0x7F, 50));
    CHECK(!validation::isValidSchedule(12, 30, 0x80, 50));
    CHECK(!validation::isValidSchedule(12, 30, 0x7F, 101));
}

static void testSchedulerDstDedup() {
    validation::ScheduleFireMark mark;

    // Initial fire on spring-forward day (2026-03-29 -> yday 87) at 08:00
    CHECK(!mark.alreadyFired(126, 87, 8, 0));
    mark.markFired(126, 87, 8, 0);

    // Same local minute does NOT double-fire
    CHECK(mark.alreadyFired(126, 87, 8, 0));

    // Next minute fires
    CHECK(!mark.alreadyFired(126, 87, 8, 1));

    // Next calendar day at 08:00 DOES fire even when DST spring-forward makes it 23h later
    CHECK(!mark.alreadyFired(126, 88, 8, 0));
    mark.markFired(126, 88, 8, 0);
    CHECK(mark.alreadyFired(126, 88, 8, 0));

    // Fall-back DST repeated local hour (e.g. 02:30 occurring twice on same yday 297)
    mark.markFired(126, 297, 2, 30);
    CHECK(mark.alreadyFired(126, 297, 2, 30));

    // Reset allows edited slot to fire again
    mark.reset();
    CHECK(!mark.alreadyFired(126, 297, 2, 30));

    // Year rollover (yday 364 -> yday 0 of next year)
    mark.markFired(126, 364, 7, 15);
    CHECK(!mark.alreadyFired(127, 0, 7, 15));
}

int main() {
    testConstantTimeEquals();
    testHostname();
    testMqttBaseTopic();
    testMqttPortAndBlePasskey();
    testParseStrictInt();
    testUtf8Truncate();
    testLimitsAndSchedule();
    testSchedulerDstDedup();

    if (g_failures == 0) {
        std::printf("ALL %d CHECKS PASSED\n", g_testsRun);
        return 0;
    }
    std::fprintf(stderr, "%d/%d CHECKS FAILED\n", g_failures, g_testsRun);
    return 1;
}
