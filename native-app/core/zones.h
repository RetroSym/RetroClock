// zones: the world clock's cities and their time zones, with the daylight saving rules
// in use in 2026 (built in, so the app does not depend on the phone's own time zone
// database, which on Belle stopped being updated years ago). Portable C++98.
#ifndef GL_ZONES_H
#define GL_ZONES_H
#include "gtypes.h"

namespace gl {

enum DstRule
{
    kDstNone = 0,
    kDstEU,         // last Sun Mar 01:00 UTC .. last Sun Oct 01:00 UTC
    kDstUS,         // 2nd Sun Mar 02:00 .. 1st Sun Nov 02:00 (local)
    kDstCuba,       // 2nd Sun Mar 00:00 .. 1st Sun Nov 01:00 (local), none in winter 2026-27
    kDstAU,         // 1st Sun Oct 02:00 .. 1st Sun Apr 03:00 (south-east Australia)
    kDstNZ,         // last Sun Sep 02:00 .. 1st Sun Apr 03:00
    kDstChile,      // Sun >= Sep 2 04:00 UTC .. Sun >= Apr 2 03:00 UTC
    kDstIsrael,     // Fri >= Mar 23 02:00 .. last Sun Oct 02:00
    kDstEgypt,      // last Fri Apr 00:00 .. last Thu Oct 24:00
    kDstLebanon     // last Sun Mar 00:00 .. last Sun Oct 00:00
};

struct City
{
    const char* name;       // "Kolkata"
    const char* region;     // "India", "NSW, Australia"
    i16 stdMin;             // standard offset from UTC, minutes
    u8 rule;                // DstRule
};

int cityCount();
const City& city(int i);
// index of "name, region" (as cityLabel writes it), or -1
int findCity(const char* label);
// "Kolkata, India"
void cityLabel(int i, char* out, int cap);

// is daylight saving on at this UTC instant (seconds since 1970)?
bool dstOn(int rule, int stdMin, i64 utc);
// offset from UTC in minutes at this instant
int cityOffset(int i, i64 utc);
// the city's wall-clock seconds at this instant
inline i64 cityTime(int i, i64 utc) { return utc + (i64)cityOffset(i, utc) * 60; }

// search: cities whose name or region has a word starting with the query (case and
// accents ignored, ASCII). Best first: name starts with it, then a word of the name,
// then the region. Returns the count written to out (at most max).
int searchCities(const char* query, int* out, int max);

} // namespace gl
#endif
