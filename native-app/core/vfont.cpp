// vfont: see vfont.h. Glyphs are designed as centre lines in a box 520 wide and 1000
// high; drawing scales that box so the stroke's outer edge just touches the height.
#include "vfont.h"

namespace gl {

namespace {

enum { kBoxW = 520, kBoxH = 1000, kDrawW = 570, kDigitAdv = 740 };   // design box, drawn width, advance

// glyph program: ops in design units
enum Op
{
    kEnd = 0,
    kMove,      // x y           start a new stroke
    kLine,      // x y           straight to here
    kArc,       // cx cy rx ry a0 a1 (degrees, 0 = right, 90 = down) along the ellipse
    kStroke,    //               finish the stroke (open)
    kLoop,      //               finish the stroke as a closed loop
    kDot        // x y           a round dot (stroke-sized, a bit larger)
};

#define M(x, y) kMove, x, y
#define L(x, y) kLine, x, y
#define A(cx, cy, rx, ry, a0, a1) kArc, cx, cy, rx, ry, a0, a1

static const short k0[] = { M(0, 260), A(260, 260, 260, 260, 180, 360), L(520, 740),
                            A(260, 740, 260, 260, 0, 180), L(0, 260), kLoop, kEnd };
static const short k1[] = { M(110, 180), L(320, 0), L(320, 1000), kStroke, kEnd };
static const short k2[] = { M(0, 255), A(255, 255, 255, 255, 180, 385), L(0, 1000), L(520, 1000), kStroke, kEnd };
static const short k3[] = { M(15, 190), A(255, 250, 240, 250, 195, 450), L(230, 500),
                            A(255, 745, 265, 255, 270, 520), kStroke, kEnd };
static const short k4[] = { M(400, 1000), L(400, 0), L(0, 690), L(520, 690), kStroke, kEnd };
static const short k5[] = { M(480, 0), L(70, 0), L(45, 470), A(265, 690, 255, 310, 220, 500), kStroke, kEnd };
static const short k6[] = { M(0, 700), A(260, 700, 260, 300, 180, 540), kLoop,
                            M(20, 700), A(480, 700, 460, 700, 180, 258), kStroke, kEnd };
static const short k7[] = { M(0, 0), L(520, 0), L(170, 1000), kStroke, kEnd };
static const short k8[] = { M(260, 0), A(260, 250, 225, 250, 270, 630), kLoop,
                            M(260, 450), A(260, 725, 260, 275, 270, 630), kLoop, kEnd };
static const short k9[] = { M(520, 300), A(260, 300, 260, 300, 0, 360), kLoop,
                            M(500, 300), A(40, 300, 460, 700, 0, 78), kStroke, kEnd };
static const short kColon[] = { kDot, 0, 290, kDot, 0, 730, kEnd };
static const short kPoint[] = { kDot, 0, 960, kEnd };
static const short kMinus[] = { M(0, 560), L(360, 560), kStroke, kEnd };

#undef M
#undef L
#undef A

struct Glyph { const short* prog; int advance; };     // advance: design units incl. side space

static bool glyph(char c, Glyph& g)
{
    static const short* const kDigits[10] = { k0, k1, k2, k3, k4, k5, k6, k7, k8, k9 };
    if (c >= '0' && c <= '9') { g.prog = kDigits[c - '0']; g.advance = kDigitAdv; return true; }
    switch (c)
    {
    case ':': g.prog = kColon; g.advance = 320; return true;
    case '.': g.prog = kPoint; g.advance = 280; return true;
    case '-': g.prog = kMinus; g.advance = 540; return true;
    case ' ': g.prog = 0; g.advance = 300; return true;
    }
    return false;
}

// design units -> path units for one glyph
struct Map
{
    int x, y, w;        // origin (path units), stroke width
    int sx, sy;         // scale: path units per 1000 design units
    int px(int dx) const { return x + w / 2 + (int)((i64)dx * sx / 1000); }
    int py(int dy) const { return y + w / 2 + (int)((i64)dy * sy / 1000); }
};

// sine of an angle in degrees (no libm on the phone side): reduce to -90..90, then a series
static double vsin(double deg)
{
    while (deg > 180) deg -= 360;
    while (deg < -180) deg += 360;
    if (deg > 90) deg = 180 - deg;
    if (deg < -90) deg = -180 - deg;
    double x = deg * 3.14159265358979323846 / 180, x2 = x * x;
    return x * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72 * (1 - x2 / 110)))));
}
static double vcos(double deg) { return vsin(deg + 90); }

} // namespace

int vfStroke(int height, int weight)
{
    static const int kPerMille[4] = { 45, 62, 85, 120 };
    if (weight < 0) weight = 0;
    if (weight > 3) weight = 3;
    int w = (int)((i64)height * kPerMille[weight] / 1000);
    return w < kAaOne / 2 ? kAaOne / 2 : w;
}

int vfAdvance(char c, int height)
{
    Glyph g;
    if (!glyph(c, g)) return 0;
    return (int)((i64)height * g.advance / 1000);
}

int vfWidth(const char* s, int height)
{
    int w = 0, lastAdv = 0, lastInk = 0;
    for (; s && *s; s++)
    {
        Glyph g;
        if (!glyph(*s, g)) continue;
        lastAdv = vfAdvance(*s, height);
        // a digit's ink ends before its side space; marks are centred, count their advance
        lastInk = (*s >= '0' && *s <= '9') ? (int)((i64)height * kDrawW / 1000) : lastAdv;
        w += lastAdv;
    }
    // the last character ends at its ink, not after its side space
    return w - lastAdv + lastInk;
}

void vfAddChar(AaPath& p, char c, int x, int y, int height, int weight)
{
    Glyph g;
    if (!glyph(c, g) || !g.prog || height <= 0) return;
    int w = vfStroke(height, weight);
    Map m;
    m.w = w;
    m.y = y;
    // digits keep their box; the narrow marks are centred in their advance
    int boxW = (int)((i64)height * kDrawW / 1000);
    m.sy = (int)((i64)(height - w) * 1000 / kBoxH);
    m.sx = (int)((i64)(boxW - w) * 1000 / kBoxW);
    m.x = x;
    if (!(c >= '0' && c <= '9'))
    {
        int adv = vfAdvance(c, height);
        m.x = x + adv / 2 - w / 2;      // design x 0 of the marks sits at the centre
        if (c == '-') m.x = x + adv / 2 - (int)((i64)360 * m.sx / 2000) - w / 2;
    }
    // points of the stroke being built
    int pts[2 * 160];
    int n = 0;
    const short* q = g.prog;
    while (*q != kEnd)
    {
        switch (*q)
        {
        case kMove:
            n = 0;
            pts[n++] = m.px(q[1]); pts[n++] = m.py(q[2]);
            q += 3;
            break;
        case kLine:
            if (n < 2 * 160) { pts[n++] = m.px(q[1]); pts[n++] = m.py(q[2]); }
            q += 3;
            break;
        case kArc:
        {
            int cx = q[1], cy = q[2], rx = q[3], ry = q[4], a0 = q[5], a1 = q[6];
            // enough steps that each chord is a few pixels at most
            int rpx = (int)(((i64)(rx > ry ? rx : ry) * (m.sy > m.sx ? m.sy : m.sx) / 1000) / kAaOne);
            int sweep = a1 - a0;
            int steps = (sweep < 0 ? -sweep : sweep) * (rpx + 8) / 360 / 2;
            if (steps < 6) steps = 6;
            if (steps > 72) steps = 72;
            for (int i = 1; i <= steps && n < 2 * 160; i++)
            {
                double a = a0 + (double)(a1 - a0) * i / steps;
                int ex = cx + (int)(rx * vcos(a) + (rx * vcos(a) < 0 ? -0.5 : 0.5));
                int ey = cy + (int)(ry * vsin(a) + (ry * vsin(a) < 0 ? -0.5 : 0.5));
                pts[n++] = m.px(ex);
                pts[n++] = m.py(ey);
            }
            q += 7;
            break;
        }
        case kStroke:
        case kLoop:
            if (n >= 2) p.addStroke(pts, n / 2, w, *q == kLoop);
            n = 0;
            q += 1;
            break;
        case kDot:
        {
            int r = w * 9 / 10;
            p.addCircle(m.px(q[1]), y + (int)((i64)(height - 2 * r) * q[2] / 1000) + r, r);
            q += 3;
            break;
        }
        default:
            return;     // bad program
        }
    }
}

int vfAddText(AaPath& p, const char* s, int x, int y, int height, int weight)
{
    int x0 = x;
    for (const char* c = s; c && *c; c++)
    {
        vfAddChar(p, *c, x, y, height, weight);
        x += vfAdvance(*c, height);
    }
    (void)x0;
    return vfWidth(s, height);
}

} // namespace gl
