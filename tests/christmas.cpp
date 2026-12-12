#include "aymm/PetScene.hpp"

#include <cstdlib>
#include <cstdio>

int main() {
    // At local midnight on Nov 15 and Jan 7 it is still the previous day in UTC.
    ::setenv("TZ", "CET-1", 1);
    ::tzset();
    struct Example { int year, month, day, hour, minute, second; bool festive; };
    const Example boundaries[] = {
        {2026, 11, 14, 23, 59, 59, false},
        {2026, 11, 15, 0, 0, 0, true},
        {2026, 12, 31, 23, 59, 59, true},
        {2027, 1, 1, 0, 0, 0, true},
        {2027, 1, 6, 23, 59, 59, true},
        {2027, 1, 7, 0, 0, 0, false},
        {2028, 2, 29, 12, 0, 0, false},
        {2028, 11, 15, 0, 0, 0, true},
    };
    for (const auto& day : boundaries) {
        std::tm local{};
        local.tm_year = day.year - 1900;
        local.tm_mon = day.month - 1;
        local.tm_mday = day.day;
        local.tm_hour = day.hour;
        local.tm_min = day.minute;
        local.tm_sec = day.second;
        local.tm_isdst = -1;
        if (aymm::is_christmas(std::mktime(&local)) != day.festive) {
            std::fprintf(stderr, "Unexpected theme on %04d-%02d-%02d\n", day.year, day.month, day.day);
            return 1;
        }
    }
}
