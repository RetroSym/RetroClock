// tests for core/zones: offsets and daylight saving changes (spot checks; the whole table
// was compared with the IANA tz database 2026f for every half hour of 2026-12 to 2027),
// labels and the city search.
#include "check.h"
#include "../core/zones.h"
#include "../core/ctime.h"
using namespace gl;

static i64 utc(int y, int mo, int d, int h, int mi) { return secsFromCivil(y, mo, d, h, mi, 0); }

static int idx(const char* label)
{
    int i = findCity(label);
    if (i < 0) printf("no city %s\n", label);
    return i;
}

static int off(const char* label, i64 t) { int i = idx(label); return i < 0 ? -99999 : cityOffset(i, t); }

int main()
{
    CHECK(cityCount() > 200);
    i64 now = utc(2026, 12, 14, 19, 0);
    CHECK_INT(off("Kolkata, India", now), 330);
    CHECK_INT(off("Kathmandu, Nepal", now), 345);
    CHECK_INT(off("London, United Kingdom", now), 0);
    CHECK_INT(off("New York, NY, USA", now), -300);
    CHECK_INT(off("Sydney, NSW, Australia", now), 660);
    CHECK_INT(off("Adelaide, SA, Australia", now), 630);
    CHECK_INT(off("Brisbane, QLD, Australia", now), 600);
    CHECK_INT(off("Auckland, New Zealand", now), 780);
    CHECK_INT(off("Santiago, Chile", now), -180);
    CHECK_INT(off("St. John's, NL, Canada", now), -210);
    CHECK_INT(off("Vancouver, BC, Canada", now), -420);
    CHECK_INT(off("Havana, Cuba", now), -240);
    CHECK_INT(off("Casablanca, Morocco", now), 0);
    CHECK_INT(off("Kiritimati, Kiribati", now), 840);

    // Europe: 2027-03-28 01:00 UTC on, 2027-10-31 01:00 UTC off
    CHECK_INT(off("Paris, France", utc(2027, 3, 28, 0, 59)), 60);
    CHECK_INT(off("Paris, France", utc(2027, 3, 28, 1, 0)), 120);
    CHECK_INT(off("London, United Kingdom", utc(2027, 10, 31, 0, 59)), 60);
    CHECK_INT(off("London, United Kingdom", utc(2027, 10, 31, 1, 0)), 0);
    CHECK_INT(off("Nuuk, Greenland", utc(2027, 7, 1, 0, 0)), -60);
    // US: 2027-03-14 02:00 local (07:00 UTC in New York) on, 2027-11-07 02:00 daylight off
    CHECK_INT(off("New York, NY, USA", utc(2027, 3, 14, 6, 59)), -300);
    CHECK_INT(off("New York, NY, USA", utc(2027, 3, 14, 7, 0)), -240);
    CHECK_INT(off("Los Angeles, CA, USA", utc(2027, 11, 7, 8, 59)), -420);
    CHECK_INT(off("Los Angeles, CA, USA", utc(2027, 11, 7, 9, 0)), -480);
    CHECK_INT(off("Phoenix, AZ, USA", utc(2027, 7, 1, 0, 0)), -420);
    // Australia: off 2027-04-04 03:00 daylight (16:00 UTC the day before), on 2027-10-03 02:00
    CHECK_INT(off("Sydney, NSW, Australia", utc(2027, 4, 3, 15, 59)), 660);
    CHECK_INT(off("Sydney, NSW, Australia", utc(2027, 4, 3, 16, 0)), 600);
    CHECK_INT(off("Sydney, NSW, Australia", utc(2027, 10, 2, 15, 59)), 600);
    CHECK_INT(off("Sydney, NSW, Australia", utc(2027, 10, 2, 16, 0)), 660);
    // New Zealand: on 2027-09-26 02:00 (14:00 UTC the day before)
    CHECK_INT(off("Auckland, New Zealand", utc(2027, 9, 25, 13, 59)), 720);
    CHECK_INT(off("Auckland, New Zealand", utc(2027, 9, 25, 14, 0)), 780);
    // Chile: off 2027-04-04 03:00 UTC, on 2027-09-05 04:00 UTC
    CHECK_INT(off("Santiago, Chile", utc(2027, 4, 4, 2, 59)), -180);
    CHECK_INT(off("Santiago, Chile", utc(2027, 4, 4, 3, 0)), -240);
    CHECK_INT(off("Santiago, Chile", utc(2027, 9, 5, 4, 0)), -180);
    // Israel: on Fri 2027-03-26 02:00, off 2027-10-31 02:00 daylight
    CHECK_INT(off("Jerusalem, Israel", utc(2027, 3, 25, 23, 59)), 120);
    CHECK_INT(off("Jerusalem, Israel", utc(2027, 3, 26, 0, 0)), 180);
    CHECK_INT(off("Jerusalem, Israel", utc(2027, 10, 30, 23, 0)), 120);
    // Egypt: on last Fri of April 2027 (Apr 30) 00:00
    CHECK_INT(off("Cairo, Egypt", utc(2027, 4, 29, 21, 59)), 120);
    CHECK_INT(off("Cairo, Egypt", utc(2027, 4, 29, 22, 0)), 180);
    // Cuba: no change in March 2027, back to standard time on 2027-11-07
    CHECK_INT(off("Havana, Cuba", utc(2027, 3, 20, 0, 0)), -240);
    CHECK_INT(off("Havana, Cuba", utc(2027, 11, 7, 4, 59)), -240);
    CHECK_INT(off("Havana, Cuba", utc(2027, 11, 7, 5, 0)), -300);
    CHECK_INT(off("Havana, Cuba", utc(2028, 3, 12, 5, 0)), -240);
    CHECK_INT(off("Beirut, Lebanon", utc(2027, 7, 1, 0, 0)), 180);

    // wall time
    int k = idx("Tokyo, Japan");
    CHECK_INT(cityTime(k, now), now + 9 * 3600);

    // labels round trip
    char b[96];
    for (int i = 0; i < cityCount(); i++)
    {
        cityLabel(i, b, sizeof(b));
        if (findCity(b) != i) { printf("label clash %s\n", b); CHECK(false); }
    }
    CHECK_INT(findCity("Nowhere, Mars"), -1);
    cityLabel(idx("Sydney, NSW, Australia"), b, 8);
    CHECK_STR(b, "Sydney,");

    // search
    int out[64];
    int n = searchCities("australia", out, 64);
    CHECK_INT(n, 8);                            // Perth too
    n = searchCities("syd", out, 64);
    CHECK_INT(n, 1);
    cityLabel(out[0], b, sizeof(b));
    CHECK_STR(b, "Sydney, NSW, Australia");
    n = searchCities("  YORK ", out, 64);       // a later word of the name, spaces trimmed
    CHECK_INT(n, 1);
    n = searchCities("san", out, 64);           // names starting with it
    CHECK(n >= 6);
    for (int i = 0; i < n; i++)
    {
        cityLabel(out[i], b, sizeof(b));
        CHECK(strncmp(b, "San", 3) == 0 || strstr(b, " San") != 0 || strstr(b, " san") != 0);
    }
    n = searchCities("india", out, 64);
    CHECK_INT(n, 12);
    n = searchCities("delhi", out, 64);
    CHECK_INT(n, 1);
    n = searchCities("lon", out, 3);            // capped
    CHECK(n >= 1 && n <= 3);
    cityLabel(out[0], b, sizeof(b));
    CHECK_STR(b, "London, United Kingdom");
    n = searchCities("", out, 5);
    CHECK_INT(n, 5);
    n = searchCities("zzz", out, 5);
    CHECK_INT(n, 0);
    // a city whose name and region both match is listed once
    n = searchCities("singapore", out, 64);
    CHECK_INT(n, 1);

    TEST_DONE("zones");
}
