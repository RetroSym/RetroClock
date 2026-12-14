// zones: see zones.h. Offsets and rules as in the IANA tz database 2026f (checked city by
// city against it for 2026-2027 on the build PC; see tests/test_zones.cpp for the spot checks).
#include "zones.h"
#include "ctime.h"

namespace gl {

#define H(h) ((h) * 60)
#define HM(h, m) ((h) * 60 + ((h) < 0 ? -(m) : (m)))

static const City kCities[] =
{
    // ---- India and South Asia
    { "Kolkata", "India", HM(5, 30), kDstNone },
    { "Mumbai", "India", HM(5, 30), kDstNone },
    { "New Delhi", "India", HM(5, 30), kDstNone },
    { "Chennai", "India", HM(5, 30), kDstNone },
    { "Bengaluru", "India", HM(5, 30), kDstNone },
    { "Hyderabad", "India", HM(5, 30), kDstNone },
    { "Ahmedabad", "India", HM(5, 30), kDstNone },
    { "Pune", "India", HM(5, 30), kDstNone },
    { "Jaipur", "India", HM(5, 30), kDstNone },
    { "Lucknow", "India", HM(5, 30), kDstNone },
    { "Kochi", "India", HM(5, 30), kDstNone },
    { "Visakhapatnam", "India", HM(5, 30), kDstNone },
    { "Colombo", "Sri Lanka", HM(5, 30), kDstNone },
    { "Kathmandu", "Nepal", HM(5, 45), kDstNone },
    { "Dhaka", "Bangladesh", H(6), kDstNone },
    { "Thimphu", "Bhutan", H(6), kDstNone },
    { "Karachi", "Pakistan", H(5), kDstNone },
    { "Lahore", "Pakistan", H(5), kDstNone },
    { "Islamabad", "Pakistan", H(5), kDstNone },
    { "Male", "Maldives", H(5), kDstNone },
    { "Kabul", "Afghanistan", HM(4, 30), kDstNone },
    // ---- East and South-East Asia
    { "Tokyo", "Japan", H(9), kDstNone },
    { "Osaka", "Japan", H(9), kDstNone },
    { "Seoul", "South Korea", H(9), kDstNone },
    { "Pyongyang", "North Korea", H(9), kDstNone },
    { "Beijing", "China", H(8), kDstNone },
    { "Shanghai", "China", H(8), kDstNone },
    { "Shenzhen", "China", H(8), kDstNone },
    { "Hong Kong", "China", H(8), kDstNone },
    { "Macau", "China", H(8), kDstNone },
    { "Taipei", "Taiwan", H(8), kDstNone },
    { "Singapore", "Singapore", H(8), kDstNone },
    { "Kuala Lumpur", "Malaysia", H(8), kDstNone },
    { "Manila", "Philippines", H(8), kDstNone },
    { "Perth", "WA, Australia", H(8), kDstNone },
    { "Ulaanbaatar", "Mongolia", H(8), kDstNone },
    { "Bangkok", "Thailand", H(7), kDstNone },
    { "Phuket", "Thailand", H(7), kDstNone },
    { "Hanoi", "Vietnam", H(7), kDstNone },
    { "Ho Chi Minh City", "Vietnam", H(7), kDstNone },
    { "Jakarta", "Indonesia", H(7), kDstNone },
    { "Bali", "Indonesia", H(8), kDstNone },
    { "Phnom Penh", "Cambodia", H(7), kDstNone },
    { "Vientiane", "Laos", H(7), kDstNone },
    { "Yangon", "Myanmar", HM(6, 30), kDstNone },
    { "Brunei", "Brunei", H(8), kDstNone },
    { "Dili", "Timor-Leste", H(9), kDstNone },
    // ---- Middle East and Central Asia
    { "Dubai", "United Arab Emirates", H(4), kDstNone },
    { "Abu Dhabi", "United Arab Emirates", H(4), kDstNone },
    { "Muscat", "Oman", H(4), kDstNone },
    { "Doha", "Qatar", H(3), kDstNone },
    { "Manama", "Bahrain", H(3), kDstNone },
    { "Kuwait City", "Kuwait", H(3), kDstNone },
    { "Riyadh", "Saudi Arabia", H(3), kDstNone },
    { "Jeddah", "Saudi Arabia", H(3), kDstNone },
    { "Mecca", "Saudi Arabia", H(3), kDstNone },
    { "Baghdad", "Iraq", H(3), kDstNone },
    { "Tehran", "Iran", HM(3, 30), kDstNone },
    { "Amman", "Jordan", H(3), kDstNone },
    { "Damascus", "Syria", H(3), kDstNone },
    { "Beirut", "Lebanon", H(2), kDstLebanon },
    { "Jerusalem", "Israel", H(2), kDstIsrael },
    { "Tel Aviv", "Israel", H(2), kDstIsrael },
    { "Istanbul", "Turkey", H(3), kDstNone },
    { "Ankara", "Turkey", H(3), kDstNone },
    { "Baku", "Azerbaijan", H(4), kDstNone },
    { "Tbilisi", "Georgia", H(4), kDstNone },
    { "Yerevan", "Armenia", H(4), kDstNone },
    { "Tashkent", "Uzbekistan", H(5), kDstNone },
    { "Almaty", "Kazakhstan", H(5), kDstNone },
    { "Astana", "Kazakhstan", H(5), kDstNone },
    { "Bishkek", "Kyrgyzstan", H(6), kDstNone },
    { "Dushanbe", "Tajikistan", H(5), kDstNone },
    { "Ashgabat", "Turkmenistan", H(5), kDstNone },
    // ---- Europe
    { "London", "United Kingdom", 0, kDstEU },
    { "Manchester", "United Kingdom", 0, kDstEU },
    { "Edinburgh", "United Kingdom", 0, kDstEU },
    { "Dublin", "Ireland", 0, kDstEU },
    { "Lisbon", "Portugal", 0, kDstEU },
    { "Reykjavik", "Iceland", 0, kDstNone },
    { "Paris", "France", H(1), kDstEU },
    { "Berlin", "Germany", H(1), kDstEU },
    { "Munich", "Germany", H(1), kDstEU },
    { "Frankfurt", "Germany", H(1), kDstEU },
    { "Hamburg", "Germany", H(1), kDstEU },
    { "Madrid", "Spain", H(1), kDstEU },
    { "Barcelona", "Spain", H(1), kDstEU },
    { "Rome", "Italy", H(1), kDstEU },
    { "Milan", "Italy", H(1), kDstEU },
    { "Amsterdam", "Netherlands", H(1), kDstEU },
    { "Brussels", "Belgium", H(1), kDstEU },
    { "Luxembourg", "Luxembourg", H(1), kDstEU },
    { "Zurich", "Switzerland", H(1), kDstEU },
    { "Geneva", "Switzerland", H(1), kDstEU },
    { "Vienna", "Austria", H(1), kDstEU },
    { "Prague", "Czechia", H(1), kDstEU },
    { "Warsaw", "Poland", H(1), kDstEU },
    { "Budapest", "Hungary", H(1), kDstEU },
    { "Copenhagen", "Denmark", H(1), kDstEU },
    { "Stockholm", "Sweden", H(1), kDstEU },
    { "Oslo", "Norway", H(1), kDstEU },
    { "Belgrade", "Serbia", H(1), kDstEU },
    { "Zagreb", "Croatia", H(1), kDstEU },
    { "Ljubljana", "Slovenia", H(1), kDstEU },
    { "Bratislava", "Slovakia", H(1), kDstEU },
    { "Monaco", "Monaco", H(1), kDstEU },
    { "Valletta", "Malta", H(1), kDstEU },
    { "Tirana", "Albania", H(1), kDstEU },
    { "Sarajevo", "Bosnia and Herzegovina", H(1), kDstEU },
    { "Skopje", "North Macedonia", H(1), kDstEU },
    { "Athens", "Greece", H(2), kDstEU },
    { "Helsinki", "Finland", H(2), kDstEU },
    { "Tallinn", "Estonia", H(2), kDstEU },
    { "Riga", "Latvia", H(2), kDstEU },
    { "Vilnius", "Lithuania", H(2), kDstEU },
    { "Kyiv", "Ukraine", H(2), kDstEU },
    { "Bucharest", "Romania", H(2), kDstEU },
    { "Sofia", "Bulgaria", H(2), kDstEU },
    { "Chisinau", "Moldova", H(2), kDstEU },
    { "Nicosia", "Cyprus", H(2), kDstEU },
    { "Minsk", "Belarus", H(3), kDstNone },
    { "Moscow", "Russia", H(3), kDstNone },
    { "Saint Petersburg", "Russia", H(3), kDstNone },
    { "Kaliningrad", "Russia", H(2), kDstNone },
    { "Samara", "Russia", H(4), kDstNone },
    { "Yekaterinburg", "Russia", H(5), kDstNone },
    { "Novosibirsk", "Russia", H(7), kDstNone },
    { "Krasnoyarsk", "Russia", H(7), kDstNone },
    { "Irkutsk", "Russia", H(8), kDstNone },
    { "Vladivostok", "Russia", H(10), kDstNone },
    { "Canary Islands", "Spain", 0, kDstEU },
    { "Azores", "Portugal", H(-1), kDstEU },
    // ---- Africa
    { "Cairo", "Egypt", H(2), kDstEgypt },
    { "Casablanca", "Morocco", 0, kDstNone },
    { "Algiers", "Algeria", H(1), kDstNone },
    { "Tunis", "Tunisia", H(1), kDstNone },
    { "Tripoli", "Libya", H(2), kDstNone },
    { "Lagos", "Nigeria", H(1), kDstNone },
    { "Abuja", "Nigeria", H(1), kDstNone },
    { "Accra", "Ghana", 0, kDstNone },
    { "Dakar", "Senegal", 0, kDstNone },
    { "Abidjan", "Ivory Coast", 0, kDstNone },
    { "Kinshasa", "DR Congo", H(1), kDstNone },
    { "Luanda", "Angola", H(1), kDstNone },
    { "Nairobi", "Kenya", H(3), kDstNone },
    { "Addis Ababa", "Ethiopia", H(3), kDstNone },
    { "Dar es Salaam", "Tanzania", H(3), kDstNone },
    { "Kampala", "Uganda", H(3), kDstNone },
    { "Khartoum", "Sudan", H(2), kDstNone },
    { "Kigali", "Rwanda", H(2), kDstNone },
    { "Johannesburg", "South Africa", H(2), kDstNone },
    { "Cape Town", "South Africa", H(2), kDstNone },
    { "Harare", "Zimbabwe", H(2), kDstNone },
    { "Lusaka", "Zambia", H(2), kDstNone },
    { "Maputo", "Mozambique", H(2), kDstNone },
    { "Windhoek", "Namibia", H(2), kDstNone },
    { "Antananarivo", "Madagascar", H(3), kDstNone },
    { "Port Louis", "Mauritius", H(4), kDstNone },
    { "Victoria", "Seychelles", H(4), kDstNone },
    // ---- Oceania
    { "Sydney", "NSW, Australia", H(10), kDstAU },
    { "Melbourne", "VIC, Australia", H(10), kDstAU },
    { "Canberra", "ACT, Australia", H(10), kDstAU },
    { "Hobart", "TAS, Australia", H(10), kDstAU },
    { "Brisbane", "QLD, Australia", H(10), kDstNone },
    { "Adelaide", "SA, Australia", HM(9, 30), kDstAU },
    { "Darwin", "NT, Australia", HM(9, 30), kDstNone },
    { "Auckland", "New Zealand", H(12), kDstNZ },
    { "Wellington", "New Zealand", H(12), kDstNZ },
    { "Christchurch", "New Zealand", H(12), kDstNZ },
    { "Fiji", "Fiji", H(12), kDstNone },
    { "Port Moresby", "Papua New Guinea", H(10), kDstNone },
    { "Guam", "Guam", H(10), kDstNone },
    { "Noumea", "New Caledonia", H(11), kDstNone },
    { "Apia", "Samoa", H(13), kDstNone },
    { "Nuku'alofa", "Tonga", H(13), kDstNone },
    { "Kiritimati", "Kiribati", H(14), kDstNone },
    { "Tahiti", "French Polynesia", H(-10), kDstNone },
    { "Honolulu", "Hawaii, USA", H(-10), kDstNone },
    // ---- North America
    { "New York", "NY, USA", H(-5), kDstUS },
    { "Washington", "DC, USA", H(-5), kDstUS },
    { "Boston", "MA, USA", H(-5), kDstUS },
    { "Philadelphia", "PA, USA", H(-5), kDstUS },
    { "Miami", "FL, USA", H(-5), kDstUS },
    { "Atlanta", "GA, USA", H(-5), kDstUS },
    { "Detroit", "MI, USA", H(-5), kDstUS },
    { "Toronto", "ON, Canada", H(-5), kDstUS },
    { "Montreal", "QC, Canada", H(-5), kDstUS },
    { "Ottawa", "ON, Canada", H(-5), kDstUS },
    { "Chicago", "IL, USA", H(-6), kDstUS },
    { "Houston", "TX, USA", H(-6), kDstUS },
    { "Dallas", "TX, USA", H(-6), kDstUS },
    { "Austin", "TX, USA", H(-6), kDstUS },
    { "New Orleans", "LA, USA", H(-6), kDstUS },
    { "Minneapolis", "MN, USA", H(-6), kDstUS },
    { "Winnipeg", "MB, Canada", H(-5), kDstNone },     // all-year daylight time since Nov 2026
    { "Mexico City", "Mexico", H(-6), kDstNone },
    { "Guadalajara", "Mexico", H(-6), kDstNone },
    { "Cancun", "Mexico", H(-5), kDstNone },
    { "Denver", "CO, USA", H(-7), kDstUS },
    { "Salt Lake City", "UT, USA", H(-7), kDstUS },
    { "Phoenix", "AZ, USA", H(-7), kDstNone },
    { "Calgary", "AB, Canada", H(-6), kDstNone },
    { "Edmonton", "AB, Canada", H(-6), kDstNone },
    { "Los Angeles", "CA, USA", H(-8), kDstUS },
    { "San Francisco", "CA, USA", H(-8), kDstUS },
    { "San Diego", "CA, USA", H(-8), kDstUS },
    { "Seattle", "WA, USA", H(-8), kDstUS },
    { "Las Vegas", "NV, USA", H(-8), kDstUS },
    { "Vancouver", "BC, Canada", H(-7), kDstNone },
    { "Tijuana", "Mexico", H(-8), kDstUS },
    { "Anchorage", "AK, USA", H(-9), kDstUS },
    { "Halifax", "NS, Canada", H(-4), kDstUS },
    { "St. John's", "NL, Canada", HM(-3, 30), kDstUS },
    { "Regina", "SK, Canada", H(-6), kDstNone },
    { "Nuuk", "Greenland", H(-2), kDstEU },
    // ---- Central America and the Caribbean
    { "Havana", "Cuba", H(-5), kDstCuba },
    { "Nassau", "Bahamas", H(-5), kDstUS },
    { "Kingston", "Jamaica", H(-5), kDstNone },
    { "Port-au-Prince", "Haiti", H(-5), kDstUS },
    { "Santo Domingo", "Dominican Republic", H(-4), kDstNone },
    { "San Juan", "Puerto Rico", H(-4), kDstNone },
    { "Port of Spain", "Trinidad and Tobago", H(-4), kDstNone },
    { "Bridgetown", "Barbados", H(-4), kDstNone },
    { "Hamilton", "Bermuda", H(-4), kDstUS },
    { "Panama City", "Panama", H(-5), kDstNone },
    { "San Jose", "Costa Rica", H(-6), kDstNone },
    { "Guatemala City", "Guatemala", H(-6), kDstNone },
    { "San Salvador", "El Salvador", H(-6), kDstNone },
    { "Tegucigalpa", "Honduras", H(-6), kDstNone },
    { "Managua", "Nicaragua", H(-6), kDstNone },
    // ---- South America
    { "Sao Paulo", "Brazil", H(-3), kDstNone },
    { "Rio de Janeiro", "Brazil", H(-3), kDstNone },
    { "Brasilia", "Brazil", H(-3), kDstNone },
    { "Manaus", "Brazil", H(-4), kDstNone },
    { "Buenos Aires", "Argentina", H(-3), kDstNone },
    { "Montevideo", "Uruguay", H(-3), kDstNone },
    { "Asuncion", "Paraguay", H(-3), kDstNone },
    { "Santiago", "Chile", H(-4), kDstChile },
    { "Lima", "Peru", H(-5), kDstNone },
    { "Bogota", "Colombia", H(-5), kDstNone },
    { "Quito", "Ecuador", H(-5), kDstNone },
    { "Caracas", "Venezuela", H(-4), kDstNone },
    { "La Paz", "Bolivia", H(-4), kDstNone },
    { "Georgetown", "Guyana", H(-4), kDstNone },
    { "Paramaribo", "Suriname", H(-3), kDstNone },
    // ---- UTC
    { "UTC", "Coordinated Universal Time", 0, kDstNone },
};

int cityCount() { return (int)(sizeof(kCities) / sizeof(kCities[0])); }
const City& city(int i)
{
    if (i < 0 || i >= cityCount()) i = cityCount() - 1;
    return kCities[i];
}

void cityLabel(int i, char* out, int cap)
{
    Text t(out, cap);
    const City& c = city(i);
    t.add(c.name).add(", ").add(c.region);
}

int findCity(const char* label)
{
    char b[96];
    for (int i = 0; i < cityCount(); i++)
    {
        cityLabel(i, b, sizeof(b));
        if (strcmp(b, label) == 0) return i;
    }
    return -1;
}

// ------------------------------------------------------------------ daylight saving
// day of month of the n-th (1..5, 5 = last) weekday wd (0 Mon) in y-m
static int nthWeekday(int y, int m, int wd, int n)
{
    if (n >= 5)
    {
        int last = daysInMonth(y, m);
        int w = weekdayOfDays(daysFromCivil(y, m, last));
        return last - ((w - wd + 7) % 7);
    }
    int w1 = weekdayOfDays(daysFromCivil(y, m, 1));
    return 1 + (wd - w1 + 7) % 7 + (n - 1) * 7;
}

// first weekday wd on or after y-m-d
static int onOrAfter(int y, int m, int d, int wd)
{
    int w = weekdayOfDays(daysFromCivil(y, m, d));
    return d + (wd - w + 7) % 7;
}

static const int kSunday = 6, kFriday = 4, kThursday = 3;

// UTC seconds of a local wall time given as minutes past midnight with offset offMin
static i64 at(int y, int m, int d, int minutes, int offMin)
{
    return daysFromCivil(y, m, d) * 86400 + (i64)(minutes - offMin) * 60;
}

bool dstOn(int rule, int stdMin, i64 utc)
{
    if (rule == kDstNone) return false;
    Civil c;
    civilFromSecs(utc, c);
    int y = c.y;
    int dstMin = stdMin + 60;
    i64 start = 0, end = 0;
    bool south = false;
    switch (rule)
    {
    case kDstEU:
        start = at(y, 3, nthWeekday(y, 3, kSunday, 5), 60, 0);
        end = at(y, 10, nthWeekday(y, 10, kSunday, 5), 60, 0);
        break;
    case kDstUS:
        start = at(y, 3, nthWeekday(y, 3, kSunday, 2), 120, stdMin);
        end = at(y, 11, nthWeekday(y, 11, kSunday, 1), 120, dstMin);
        break;
    case kDstCuba:
        start = at(y, 3, nthWeekday(y, 3, kSunday, 2), 0, stdMin);
        end = at(y, 11, nthWeekday(y, 11, kSunday, 1), 60, dstMin);
        // Cuba kept daylight time from March 2026 until November 2027
        if (y == 2026) end = at(2027, 1, 1, 0, 0);
        if (y == 2027) start = at(2027, 1, 1, 0, 0);
        break;
    case kDstAU:
        south = true;
        start = at(y, 10, nthWeekday(y, 10, kSunday, 1), 120, stdMin);
        end = at(y, 4, nthWeekday(y, 4, kSunday, 1), 180, dstMin);
        break;
    case kDstNZ:
        south = true;
        start = at(y, 9, nthWeekday(y, 9, kSunday, 5), 120, stdMin);
        end = at(y, 4, nthWeekday(y, 4, kSunday, 1), 180, dstMin);
        break;
    case kDstChile:
        south = true;
        start = at(y, 9, onOrAfter(y, 9, 2, kSunday), 240, 0);
        end = at(y, 4, onOrAfter(y, 4, 2, kSunday), 180, 0);
        break;
    case kDstIsrael:
        start = at(y, 3, onOrAfter(y, 3, 23, kFriday), 120, stdMin);
        end = at(y, 10, nthWeekday(y, 10, kSunday, 5), 120, dstMin);
        break;
    case kDstEgypt:
        start = at(y, 4, nthWeekday(y, 4, kFriday, 5), 0, stdMin);
        end = at(y, 10, nthWeekday(y, 10, kThursday, 5), 24 * 60, dstMin);
        break;
    case kDstLebanon:
        start = at(y, 3, nthWeekday(y, 3, kSunday, 5), 0, stdMin);
        end = at(y, 10, nthWeekday(y, 10, kSunday, 5), 0, dstMin);
        break;
    default:
        return false;
    }
    if (south) return utc >= start || utc < end;
    return utc >= start && utc < end;
}

int cityOffset(int i, i64 utc)
{
    const City& c = city(i);
    return c.stdMin + (dstOn(c.rule, c.stdMin, utc) ? 60 : 0);
}

// ------------------------------------------------------------------ search
static char low(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }
static bool isWordChar(char c) { c = low(c); return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }

// does a word of s start with q (q already trimmed); 2: s itself starts with q, 1: a later word, 0: no
static int wordMatch(const char* s, const char* q, int qn)
{
    for (int i = 0; s[i]; i++)
    {
        if (i > 0 && isWordChar(s[i - 1])) continue;
        int k = 0;
        while (k < qn && s[i + k] && low(s[i + k]) == low(q[k])) k++;
        if (k == qn) return i == 0 ? 2 : 1;
    }
    return 0;
}

int searchCities(const char* query, int* out, int max)
{
    while (*query == ' ') query++;
    int qn = (int)strlen(query);
    while (qn > 0 && query[qn - 1] == ' ') qn--;
    int n = 0;
    if (max <= 0) return 0;
    // three passes keep the best kinds of match first, table order within each
    for (int pass = 0; pass < 3 && n < max; pass++)
        for (int i = 0; i < cityCount() && n < max; i++)
        {
            const City& c = kCities[i];
            int a = qn ? wordMatch(c.name, query, qn) : 2;
            int b = qn ? wordMatch(c.region, query, qn) : 0;
            int kind = a == 2 ? 0 : (a == 1 ? 1 : (b ? 2 : 3));
            if (kind == pass) out[n++] = i;
        }
    return n;
}

} // namespace gl
