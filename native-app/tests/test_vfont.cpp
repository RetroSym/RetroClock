// tests for core/vfont: every character stays inside its box at every weight, digits are
// all as wide, widths add up, and unknown characters draw nothing.
#include "check.h"
#include "../core/vfont.h"
using namespace gl;

int main()
{
    const char* all = "0123456789:.- ";
    int sizes[] = { 12, 18, 40, 100, 160 };
    for (unsigned si = 0; si < sizeof(sizes) / sizeof(sizes[0]); si++)
        for (int wt = kVfThin; wt <= kVfBold; wt++)
            for (const char* c = all; *c; c++)
            {
                int h = sizes[si] * kAaOne;
                AaPath p;
                vfAddChar(p, *c, 10 * kAaOne, 5 * kAaOne, h, wt);
                CHECK(p.ok());
                int x1, y1, x2, y2;
                if (*c == ' ') { CHECK(!p.bounds(x1, y1, x2, y2)); continue; }
                CHECK(p.bounds(x1, y1, x2, y2));
                int adv = vfAdvance(*c, h);
                // inside the advance (a pixel of slack for rounding) and the height
                if (x1 < 10 * kAaOne - kAaOne || x2 > 10 * kAaOne + adv + kAaOne ||
                    y1 < 5 * kAaOne - kAaOne || y2 > 5 * kAaOne + h + kAaOne)
                {
                    printf("'%c' h%d w%d out of box: %d..%d x %d..%d (adv %d)\n", *c, sizes[si], wt,
                           x1 - 10 * kAaOne, x2 - 10 * kAaOne, y1 - 5 * kAaOne, y2 - 5 * kAaOne, adv);
                    CHECK(false);
                }
                // digits fill their height (top and bottom touch, within a pixel or 2%)
                if (*c >= '0' && *c <= '9')
                {
                    int slack = h / 50 > kAaOne ? h / 50 : kAaOne;   // the 6 and 9 tails stop just short
                    if (y1 - 5 * kAaOne > slack || 5 * kAaOne + h - y2 > slack)
                    {
                        printf("'%c' h%d w%d short: %d..%d of %d\n", *c, sizes[si], wt, y1 - 5 * kAaOne, y2 - 5 * kAaOne, h);
                        CHECK(false);
                    }
                }
            }
    // tabular digits
    int h = 64 * kAaOne;
    for (char c = '0'; c <= '9'; c++) CHECK_INT(vfAdvance(c, h), vfAdvance('0', h));
    CHECK_INT(vfAdvance('x', h), 0);
    CHECK_INT(vfWidth("", h), 0);
    CHECK_INT(vfWidth("12", h), vfWidth("88", h));
    CHECK(vfWidth("12:27", h) > vfWidth("1:27", h));
    CHECK(vfWidth("1", h) < vfAdvance('1', h));      // no side space after the last one
    CHECK_INT(vfWidth("1x", h), vfWidth("1", h));     // unknown characters are skipped
    // ink fills some pixels and is anti-aliased (some partial pixels)
    AaPath p;
    int w = vfAddText(p, "8", 0, 0, 40 * kAaOne, kVfRegular);
    CHECK_INT(w, vfWidth("8", 40 * kAaOne));
    static u8 cov[40 * 40];
    aaCoverage(p, 40, 40, cov);
    int full = 0, part = 0;
    for (int i = 0; i < 40 * 40; i++) { if (cov[i] == 255) full++; else if (cov[i]) part++; }
    CHECK(full > 50);
    CHECK(part > 30);
    // heavier weights have more ink
    int ink[4];
    for (int wt = 0; wt < 4; wt++)
    {
        AaPath q;
        vfAddChar(q, '0', 0, 0, 40 * kAaOne, wt);
        aaCoverage(q, 40, 40, cov);
        ink[wt] = 0;
        for (int i = 0; i < 40 * 40; i++) ink[wt] += cov[i];
    }
    CHECK(ink[0] < ink[1] && ink[1] < ink[2] && ink[2] < ink[3]);
    TEST_DONE("vfont");
}
