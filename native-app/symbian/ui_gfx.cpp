// ui_gfx: see ui_gfx.h (painter from RetroGallery; icons and digits are RetroClock's)
#include <coemain.h>
#include <w32std.h>
#include <utf.h>
#include "ui_gfx.h"
#include "bmputil.h"
#include "../core/aa.h"
#include "../core/vfont.h"

using gl::AaPath;
static inline TInt Fx(TInt aPx) { return aPx * gl::kAaOne; }            // pixel edge
static inline TInt Fc(TInt aPx) { return aPx * gl::kAaOne + gl::kAaOne / 2; }   // pixel centre

TUint32 UiBlend(TUint32 c1, TUint32 c2, TInt a)
    {
    TUint32 out = 0;
    for (TInt sh = 16; sh >= 0; sh -= 8)
        {
        TInt x = (c1 >> sh) & 255;
        TInt y = (c2 >> sh) & 255;
        TInt v = x + ((y - x) * a + (y >= x ? 500 : -500)) / 1000;
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        out |= ((TUint32)v) << sh;
        }
    return out;
    }

TUint32 UiScale(TUint32 c, TInt f)
    {
    TUint32 out = 0;
    for (TInt sh = 16; sh >= 0; sh -= 8)
        {
        TInt v = (TInt)((c >> sh) & 255) * f / 1000;
        if (v > 255) v = 255;
        out |= ((TUint32)v) << sh;
        }
    return out;
    }

// ------------------------------------------------------------------ fonts
CUiFonts* CUiFonts::NewL(CFbsBitmapDevice* aDevice)
    {
    CUiFonts* self = new (ELeave) CUiFonts;
    self->iDev = aDevice;
    self->iBase = CCoeEnv::Static()->NormalFont()->FontSpecInTwips();
    self->iBase.iFontStyle.SetBitmapType(EAntiAliasedGlyphBitmap);
    return self;
    }

CUiFonts::~CUiFonts()
    {
    for (TInt i = 0; i < iCount; i++)
        iDev->ReleaseFont(iFont[i]);
    }

CFont* CUiFonts::Font(TInt aPx, TBool aBold)
    {
    aBold = aBold ? 1 : 0;
    for (TInt i = 0; i < iCount; i++)
        if (iPx[i] == aPx && iBold[i] == aBold)
            return iFont[i];
    TFontSpec spec = iBase;
    spec.iHeight = aPx;
    spec.iFontStyle.SetStrokeWeight(aBold ? EStrokeWeightBold : EStrokeWeightNormal);
    CFont* f = NULL;
    if (iDev->GetNearestFontToDesignHeightInPixels(f, spec) != KErrNone || !f)
        return const_cast<CFont*>(CCoeEnv::Static()->NormalFont());   // never released (not in the table)
    if (iCount == KMax)
        {
        // table full: drop the oldest
        iDev->ReleaseFont(iFont[0]);
        for (TInt k = 1; k < KMax; k++)
            { iPx[k - 1] = iPx[k]; iBold[k - 1] = iBold[k]; iFont[k - 1] = iFont[k]; }
        iCount--;
        }
    iPx[iCount] = aPx;
    iBold[iCount] = aBold;
    iFont[iCount] = f;
    iCount++;
    return f;
    }

// ------------------------------------------------------------------ painter
TUiPainter::TUiPainter(CFbsBitGc& aGc, CUiFonts& aFonts, TInt aW)
    : iGc(aGc), iFonts(aFonts), iW(aW), iTarget(NULL), iClipOn(EFalse)
    {
    }

void TUiPainter::SetOrigin(const TPoint& aOrigin)
    {
    iOrigin = aOrigin;
    iGc.SetOrigin(aOrigin);
    }

void TUiPainter::SetClip(const TRect& aRect)
    {
    iGc.SetClippingRect(aRect);          // CFbsBitGc moves it by the origin
    iClip = aRect;
    iClip.Move(iOrigin);
    iClipOn = ETrue;
    }

void TUiPainter::NoClip()
    {
    iGc.CancelClippingRect();
    iClipOn = EFalse;
    }

TBool TUiPainter::Fill(AaPath& aPath, TUint32 aCol)
    {
    if (!iTarget || !aPath.ok()) return EFalse;
    if (!aPath.edges()) return ETrue;
    TBmpLock lock(*iTarget);
    gl::Image im = BmpImage(*iTarget);
    if (!im.px) return EFalse;
    gl::AaClip c;
    if (iClipOn) { c.x1 = iClip.iTl.iX; c.y1 = iClip.iTl.iY; c.x2 = iClip.iBr.iX; c.y2 = iClip.iBr.iY; }
    else { c.x1 = 0; c.y1 = 0; c.x2 = im.w; c.y2 = im.h; }
    gl::aaFill(aPath, im, aCol, 255, c, iOrigin.iX, iOrigin.iY);
    return ETrue;
    }

TBool TUiPainter::PolyF(const TInt* aXy, TInt aN, TUint32 aCol)
    {
    if (!iTarget || aN < 3) return !!iTarget;
    AaPath path;
    path.moveTo(aXy[0], aXy[1]);
    for (TInt i = 1; i < aN; i++) path.lineTo(aXy[2 * i], aXy[2 * i + 1]);
    path.close(0);
    return Fill(path, aCol);
    }

TBool TUiPainter::LinesF(const TInt* aXy, TInt aN, TUint32 aCol, TInt aW256)
    {
    if (!iTarget) return EFalse;
    AaPath path;
    path.addStroke(aXy, aN, aW256);
    return Fill(path, aCol);
    }

void TUiPainter::Rect(TInt x1, TInt y1, TInt x2, TInt y2, TUint32 aCol)
    {
    if (x2 <= x1 || y2 <= y1) return;
    iGc.SetPenStyle(CGraphicsContext::ENullPen);
    iGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    iGc.SetBrushColor(UiRgb(aCol));
    iGc.DrawRect(TRect(x1, y1, x2, y2));
    }

void TUiPainter::RRect(TInt x1, TInt y1, TInt x2, TInt y2, TInt r, TUint32 aCol)
    {
    TInt m = Min((x2 - x1) / 2, (y2 - y1) / 2);
    if (r > m) r = m;
    if (r < 2) { Rect(x1, y1, x2, y2, aCol); return; }
    if (iTarget)
        {
        // straight parts with the gc, the four round corners smooth
        Rect(x1 + r, y1, x2 - r, y2, aCol);
        Rect(x1, y1 + r, x1 + r, y2 - r, aCol);
        Rect(x2 - r, y1 + r, x2, y2 - r, aCol);
        AaPath path;
        TInt R = Fx(r);
        TInt cx[4] = { Fx(x1 + r), Fx(x2 - r), Fx(x2 - r), Fx(x1 + r) };
        TInt cy[4] = { Fx(y1 + r), Fx(y1 + r), Fx(y2 - r), Fx(y2 - r) };
        for (TInt k = 0; k < 4; k++)
            {
            // quarter disc: centre, then round from one side to the next
            TInt q = (k + 2) & 3;          // top-left starts at the left (quarter 2)
            path.moveTo(cx[k], cy[k]);
            TInt step = r < 3 ? 16 : (r < 10 ? 8 : (r < 40 ? 4 : 2));
            for (TInt a = q * 64; a <= q * 64 + 64; a += step)
                path.lineTo(cx[k] + (TInt)(((TInt64)R * gl::aaCos(a) + 32768) >> 16),
                            cy[k] + (TInt)(((TInt64)R * gl::aaSin(a) + 32768) >> 16));
            path.close(1);
            }
        if (Fill(path, aCol)) return;
        }
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(1, 1));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    iGc.SetBrushColor(UiRgb(aCol));
    iGc.DrawRoundRect(TRect(x1, y1, x2, y2), TSize(r, r));
    }

void TUiPainter::Frame(TInt x1, TInt y1, TInt x2, TInt y2, TUint32 aCol)
    {
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(1, 1));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ENullBrush);
    iGc.DrawRect(TRect(x1, y1, x2, y2));
    }

void TUiPainter::Circle(TInt cx, TInt cy, TInt r, TUint32 aCol)
    {
    if (r < 1) r = 1;
    if (iTarget)
        {
        // same box as the gc's ellipse: 2r+1 pixels across
        AaPath path;
        path.addCircle(Fc(cx), Fc(cy), Fx(r) + gl::kAaOne / 2);
        if (Fill(path, aCol)) return;
        }
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(1, 1));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    iGc.SetBrushColor(UiRgb(aCol));
    iGc.DrawEllipse(TRect(cx - r, cy - r, cx + r + 1, cy + r + 1));
    }

void TUiPainter::Ring(TInt cx, TInt cy, TInt r, TUint32 aCol, TInt aW)
    {
    if (aW < 1) aW = 1;
    if (iTarget)
        {
        // the gc's pen sits across the circle's edge: half in, half out
        AaPath path;
        path.addRing(Fc(cx), Fc(cy), Fx(r) + gl::kAaOne / 2 + Fx(aW) / 2, Fx(aW));
        if (Fill(path, aCol)) return;
        }
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(aW, aW));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ENullBrush);
    iGc.DrawEllipse(TRect(cx - r, cy - r, cx + r + 1, cy + r + 1));
    iGc.SetPenSize(TSize(1, 1));
    }

void TUiPainter::Poly(const TPoint* aPts, TInt aN, TUint32 aCol)
    {
    if (iTarget && aN <= 16)
        {
        TInt xy[32];
        for (TInt i = 0; i < aN; i++) { xy[2 * i] = Fc(aPts[i].iX); xy[2 * i + 1] = Fc(aPts[i].iY); }
        if (PolyF(xy, aN, aCol)) return;
        }
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(1, 1));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    iGc.SetBrushColor(UiRgb(aCol));
    iGc.DrawPolygon(aPts, aN, CGraphicsContext::EWinding);
    }

void TUiPainter::Lines(const TPoint* aPts, TInt aN, TUint32 aCol, TInt aW)
    {
    if (iTarget && aN <= 16)
        {
        TInt xy[32];
        for (TInt i = 0; i < aN; i++) { xy[2 * i] = Fc(aPts[i].iX); xy[2 * i + 1] = Fc(aPts[i].iY); }
        if (LinesF(xy, aN, aCol, Fx(Max(1, aW)))) return;
        }
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(aW, aW));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ENullBrush);
    iGc.DrawPolyLine(aPts, aN);
    iGc.SetPenSize(TSize(1, 1));
    }

TInt TUiPainter::Width(const TDesC& aText, TInt aSize, TBool aBold)
    {
    return iFonts.Font(aSize, aBold)->TextWidthInPixels(aText);
    }

void TUiPainter::Text(TInt x, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TBool aBold)
    {
    if (aText.Length() == 0) return;
    CFont* f = iFonts.Font(aSize, aBold);
    iGc.UseFont(f);
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ENullBrush);
    // the python painter puts the baseline at y + 0.82*size
    iGc.DrawText(aText, TPoint(x, y + (aSize * 82) / 100));
    iGc.DiscardFont();
    }

void TUiPainter::Fit(const TDesC& aText, TInt aSize, TInt aMaxW, TBool aBold, TDes& aOut)
    {
    aOut.Zero();
    if (aMaxW <= 0) return;
    CFont* f = iFonts.Font(aSize, aBold);
    TPtrC t = aText.Left(aOut.MaxLength());
    if (f->TextWidthInPixels(t) <= aMaxW && t.Length() == aText.Length())
        { aOut.Copy(t); return; }
    _LIT(KDots, "..");
    TInt n = f->TextCount(t, aMaxW - f->TextWidthInPixels(KDots));
    if (n > aOut.MaxLength() - 2) n = aOut.MaxLength() - 2;
    if (n < 0) n = 0;
    aOut.Copy(t.Left(n));
    aOut.TrimRight();
    aOut.Append(KDots);
    }

void TUiPainter::TextFit(TInt x, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TInt aMaxW, TBool aBold)
    {
    TBuf<160> b;
    Fit(aText, aSize, aMaxW, aBold, b);
    Text(x, y, b, aCol, aSize, aBold);
    }

void TUiPainter::TextCentre(TInt cx, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TBool aBold)
    {
    Text(cx - Width(aText, aSize, aBold) / 2, y, aText, aCol, aSize, aBold);
    }

TInt TUiPainter::Wrap(const TDesC& aText, TInt x, TInt y, TInt aMaxW, TInt aSize, TUint32 aCol,
                      TInt aMaxLines, TBool aBold, TInt aStep, TBool aDraw)
    {
    CFont* f = iFonts.Font(aSize, aBold);
    if (aStep <= 0) aStep = aSize * 135 / 100;
    TInt n = 0;
    TInt pos = 0;
    TInt len = aText.Length();
    while (pos < len && n < aMaxLines)
        {
        while (pos < len && aText[pos] == ' ') pos++;
        if (pos >= len) break;
        TPtrC rest = aText.Mid(pos);
        TInt fit = f->TextCount(rest, aMaxW);
        if (fit <= 0) fit = 1;
        TInt take = fit;
        if (fit < rest.Length())
            {
            // break at the last space that fits
            TInt sp = fit;
            while (sp > 0 && rest[sp] != ' ') sp--;
            if (sp > 0) take = sp;
            }
        TPtrC line = rest.Left(take);
        if (aDraw)
            {
            if (n == aMaxLines - 1 && pos + take < len)
                TextFit(x, y, rest, aCol, aSize, aMaxW, aBold);
            else
                Text(x, y, line, aCol, aSize, aBold);
            }
        pos += take;
        y += aStep;
        n++;
        }
    return n;
    }

void TUiPainter::RFrame(TInt x1, TInt y1, TInt x2, TInt y2, TInt r, TUint32 aCol, TInt aW)
    {
    if (x2 <= x1 || y2 <= y1) return;
    if (iTarget)
        {
        AaPath path;
        path.addRoundRect(Fx(x1), Fx(y1), Fx(x2), Fx(y2), Fx(r));
        TInt rr = r - aW;
        if (rr < 0) rr = 0;
        path.addRoundRect(Fx(x1 + aW), Fx(y1 + aW), Fx(x2 - aW), Fx(y2 - aW), Fx(rr), ETrue);
        if (Fill(path, aCol)) return;
        }
    iGc.SetPenStyle(CGraphicsContext::ESolidPen);
    iGc.SetPenSize(TSize(aW, aW));
    iGc.SetPenColor(UiRgb(aCol));
    iGc.SetBrushStyle(CGraphicsContext::ENullBrush);
    iGc.DrawRoundRect(TRect(x1, y1, x2, y2), TSize(r, r));
    iGc.SetPenSize(TSize(1, 1));
    }

void TUiPainter::Arc(TInt cx, TInt cy, TInt r, TInt aW, TInt aPermille, TUint32 aCol)
    {
    if (aPermille <= 0) return;
    if (aPermille >= 1000) { Ring(cx, cy, r + aW / 2, aCol, aW); return; }
    // points every ~3 pixels along the arc; 1/256 turn units for the sine table
    TInt steps = (TInt)((TInt64)r * 6283 * aPermille / 1000000 / 3);
    if (steps < 8) steps = 8;
    if (steps > 120) steps = 120;
    TInt xy[2 * 121];
    for (TInt i = 0; i <= steps; i++)
        {
        TInt k = -64 + (TInt)((TInt64)256 * aPermille * i / steps / 1000);   // -64: 12 o'clock
        xy[2 * i] = Fc(cx) + (TInt)(((TInt64)Fx(r) * gl::aaCos(k)) >> 16);
        xy[2 * i + 1] = Fc(cy) + (TInt)(((TInt64)Fx(r) * gl::aaSin(k)) >> 16);
        }
    LinesF(xy, steps + 1, aCol, Fx(aW));
    }

void TUiPainter::TextRight(TInt x2, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TBool aBold)
    {
    Text(x2 - Width(aText, aSize, aBold), y, aText, aCol, aSize, aBold);
    }

TInt TUiPainter::Digits(TInt x, TInt y, const char* aText, TInt aH, TInt aWeight, TUint32 aCol)
    {
    AaPath path;
    TInt w = gl::vfAddText(path, aText, Fx(x), Fx(y), Fx(aH), aWeight);
    if (!Fill(path, aCol))
        {
        // no smooth target: plain text in the system font, same box
        TBuf<32> b;
        UiUtf8(aText, b);
        Text(x, y, b, aCol, aH, aWeight >= gl::kVfBold);
        }
    return (w + gl::kAaOne - 1) / gl::kAaOne;
    }

TInt TUiPainter::DigitsWidth(const char* aText, TInt aH)
    {
    return (gl::vfWidth(aText, Fx(aH)) + gl::kAaOne - 1) / gl::kAaOne;
    }

// ------------------------------------------------------------------ icons
// Outline icons drawn as strokes. Shapes are in 1/1000 of the icon size s, centred
// on (0, 0) (so -500..500 spans the box), y down.
namespace {

class TIconPen
    {
public:
    TIconPen(AaPath& aPath, TInt cx, TInt cy, TInt s)
        : iPath(aPath), iCx(Fc(cx)), iCy(Fc(cy)), iS(s) {}
    TInt X(TInt v) const { return iCx + (TInt)((TInt64)v * iS * gl::kAaOne / 1000); }
    TInt Y(TInt v) const { return iCy + (TInt)((TInt64)v * iS * gl::kAaOne / 1000); }
    TInt W(TInt aPermille) const { TInt w = iS * gl::kAaOne * aPermille / 1000; return w < 300 ? 300 : w; }
    // stroke through n points (pairs in a)
    void Line(const TInt* a, TInt n, TInt aW, TBool aClosed = EFalse)
        {
        TInt xy[2 * 24];
        if (n > 24) n = 24;
        for (TInt i = 0; i < n; i++) { xy[2 * i] = X(a[2 * i]); xy[2 * i + 1] = Y(a[2 * i + 1]); }
        iPath.addStroke(xy, n, aW, aClosed);
        }
    void Seg(TInt x1, TInt y1, TInt x2, TInt y2, TInt aW)
        { TInt a[4] = { x1, y1, x2, y2 }; Line(a, 2, aW); }
    // elliptical arc from a0 to a1 (1/256 turn, 0 = right, 64 = down), stroked
    void ArcS(TInt cx, TInt cy, TInt rx, TInt ry, TInt a0, TInt a1, TInt aW, TBool aClosed = EFalse)
        {
        TInt xy[2 * 66];
        TInt n = 0;
        TInt span = a1 - a0;
        TInt steps = (span < 0 ? -span : span) / 4;
        if (steps < 4) steps = 4;
        if (steps > 64) steps = 64;
        for (TInt i = 0; i <= steps; i++)
            {
            TInt k = a0 + span * i / steps;
            xy[n++] = X(cx) + (TInt)((TInt64)rx * iS * gl::kAaOne / 1000 * gl::aaCos(k) >> 16);
            xy[n++] = Y(cy) + (TInt)((TInt64)ry * iS * gl::kAaOne / 1000 * gl::aaSin(k) >> 16);
            }
        iPath.addStroke(xy, n / 2, aW, aClosed);
        }
    void Circle(TInt cx, TInt cy, TInt r, TInt aW) { ArcS(cx, cy, r, r, 0, 256, aW, ETrue); }
    void Dot(TInt cx, TInt cy, TInt r) { iPath.addCircle(X(cx), Y(cy), (TInt)((TInt64)r * iS * gl::kAaOne / 1000)); }
    void Poly(const TInt* a, TInt n)
        {
        iPath.moveTo(X(a[0]), Y(a[1]));
        for (TInt i = 1; i < n; i++) iPath.lineTo(X(a[2 * i]), Y(a[2 * i + 1]));
        iPath.close(0);
        }
private:
    AaPath& iPath;
    TInt iCx, iCy, iS;
    };

} // namespace

void TUiPainter::Icon(TInt aIcon, TInt cx, TInt cy, TInt s, TUint32 aCol)
    {
    if (s < 4) s = 4;
    AaPath path;
    TIconPen p(path, cx, cy, s);
    TInt w = p.W(85);           // outline weight
    switch (aIcon)
        {
    case EIcAlarm:
        p.Circle(0, 60, 330, w);
        { TInt h[] = { 0, -130, 0, 70, 140, 170 }; p.Line(h, 3, w); }
        p.ArcS(-330, -300, 140, 140, 96, 224, w);       // bells
        p.ArcS(330, -300, 140, 140, -96, 32, w);
        p.Seg(-220, 340, -330, 450, w);
        p.Seg(220, 340, 330, 450, w);
        break;
    case EIcGlobe:
        p.Circle(0, 0, 420, w);
        p.ArcS(0, 0, 170, 420, 0, 256, w, ETrue);
        p.Seg(-420, 0, 420, 0, w);
        p.Seg(-360, -210, 360, -210, w);
        p.Seg(-360, 210, 360, 210, w);
        break;
    case EIcHourglass:
        {
        p.Seg(-330, -440, 330, -440, w);
        p.Seg(-330, 440, 330, 440, w);
        TInt b[] = { -250, -440, -250, -260, 0, -20, 250, -260, 250, -440 };
        p.Line(b, 5, w);
        TInt c[] = { -250, 440, -250, 260, 0, 20, 250, 260, 250, 440 };
        p.Line(c, 5, w);
        TInt sand[] = { -150, 400, 0, 230, 150, 400 };
        p.Poly(sand, 3);
        break;
        }
    case EIcStopwatch:
        p.Circle(0, 70, 350, w);
        p.Seg(-110, -420, 110, -420, w);
        p.Seg(0, -420, 0, -290, w);
        p.Seg(0, 70, 0, -110, w);
        p.Seg(270, -230, 340, -300, w);
        break;
    case EIcBed:
        {
        p.Seg(-460, -260, -460, 380, w);
        p.Seg(-460, 220, 460, 220, w);
        p.Seg(460, 60, 460, 380, w);
        TInt body[] = { -150, 220, -150, -120, 300, -120, 460, 40, 460, 60 };
        p.Line(body, 5, w);
        p.Circle(-300, 40, 95, w);
        break;
        }
    case EIcPlus:
        p.Seg(0, -380, 0, 380, p.W(100));
        p.Seg(-380, 0, 380, 0, p.W(100));
        break;
    case EIcMore:
        p.Dot(0, -330, 80); p.Dot(0, 0, 80); p.Dot(0, 330, 80);
        break;
    case EIcClose:
        p.Seg(-320, -320, 320, 320, w);
        p.Seg(320, -320, -320, 320, w);
        break;
    case EIcPlay:
        { TInt t[] = { -280, -400, 400, 0, -280, 400 }; p.Poly(t, 3); p.Line(t, 3, p.W(60), ETrue); break; }
    case EIcPause:
        p.Seg(-200, -350, -200, 350, p.W(160));
        p.Seg(200, -350, 200, 350, p.W(160));
        break;
    case EIcBackspace:
        {
        TInt b[] = { -180, -320, 440, -320, 440, 320, -180, 320, -470, 0 };
        p.Line(b, 5, w, ETrue);
        p.Seg(0, -130, 260, 130, w);
        p.Seg(260, -130, 0, 130, w);
        break;
        }
    case EIcSun:
        p.Circle(0, 0, 190, w);
        for (TInt k = 0; k < 8; k++)
            {
            TInt a = k * 32;
            TInt x1 = (TInt)((TInt64)310 * gl::aaCos(a) >> 16), y1 = (TInt)((TInt64)310 * gl::aaSin(a) >> 16);
            TInt x2 = (TInt)((TInt64)440 * gl::aaCos(a) >> 16), y2 = (TInt)((TInt64)440 * gl::aaSin(a) >> 16);
            p.Seg(x1, y1, x2, y2, w);
            }
        break;
    case EIcMoon:
        p.ArcS(40, 0, 380, 380, 40, 216, w);
        p.ArcS(-150, -60, 300, 300, 40, 216, w);
        break;
    case EIcTrash:
        {
        p.Seg(-380, -280, 380, -280, w);
        p.Seg(-120, -400, 120, -400, w);
        TInt b[] = { -290, -280, -230, 430, 230, 430, 290, -280 };
        p.Line(b, 4, w);
        p.Seg(-80, -100, -80, 260, w);
        p.Seg(80, -100, 80, 260, w);
        break;
        }
    case EIcCheck:
        { TInt c[] = { -380, 20, -120, 280, 400, -260 }; p.Line(c, 3, p.W(100)); break; }
    case EIcDown:
        { TInt c[] = { -330, -150, 0, 180, 330, -150 }; p.Line(c, 3, w); break; }
    case EIcUp:
        { TInt c[] = { -330, 150, 0, -180, 330, 150 }; p.Line(c, 3, w); break; }
    case EIcBell:
        {
        TInt b[] = { -320, 260, -320, -20 };
        p.Line(b, 2, w);
        p.ArcS(0, -20, 320, 340, 128, 256, w);
        p.Seg(320, -20, 320, 260, w);
        p.Seg(-420, 270, 420, 270, w);
        p.ArcS(0, 330, 110, 110, 0, 128, w);
        break;
        }
    case EIcSearch:
        p.Circle(-80, -80, 290, w);
        p.Seg(130, 130, 420, 420, p.W(100));
        break;
    case EIcBack:
        p.Seg(420, 0, -400, 0, w);
        { TInt a[] = { -80, -330, -410, 0, -80, 330 }; p.Line(a, 3, w); }
        break;
    case EIcReset:
        p.ArcS(0, 30, 360, 360, -96, 160, w);
        { TInt a[] = { -330, -350, -160, -300, -220, -130 }; p.Line(a, 3, w); }
        break;
    case EIcLabel:
        {
        TInt b[] = { -440, -250, 240, -250, 450, 0, 240, 250, -440, 250 };
        p.Line(b, 5, w, ETrue);
        break;
        }
    case EIcVibrate:
        {
        TInt b[] = { -170, -400, 170, -400, 170, 400, -170, 400 };
        p.Line(b, 4, w, ETrue);
        p.Seg(-330, -200, -330, 200, w);
        p.Seg(330, -200, 330, 200, w);
        p.Seg(-460, -110, -460, 110, w);
        p.Seg(460, -110, 460, 110, w);
        break;
        }
    case EIcKeyboard:
        {
        TInt b[] = { -460, -300, 460, -300, 460, 300, -460, 300 };
        p.Line(b, 4, w, ETrue);
        for (TInt r = 0; r < 2; r++)
            for (TInt k = 0; k < 5; k++)
                p.Dot(-280 + k * 140, -150 + r * 140, 50);
        p.Seg(-200, 160, 200, 160, w);
        break;
        }
    case EIcClockFace:
        p.Circle(0, 0, 420, w);
        p.Seg(0, 0, 0, -260, w);
        p.Seg(0, 0, 190, 110, w);
        break;
    case EIcChevron:
        { TInt c[] = { -120, -330, 210, 0, -120, 330 }; p.Line(c, 3, w); break; }
    case EIcMusic:              // two eighth notes on a beam
        p.Dot(-250, 280, 150);
        p.Dot(270, 200, 150);
        p.Seg(-110, 280, -110, -280, w);
        p.Seg(410, 200, 410, -360, w);
        { TInt b[] = { -110, -280, 410, -360, 410, -220, -110, -140 }; p.Poly(b, 4); }
        break;
    case EIcPerson:
        p.Circle(0, -190, 190, w);
        p.ArcS(0, 420, 380, 330, 128, 256, w);
        break;
    case EIcAlbum:              // a disc
        p.Circle(0, 0, 420, w);
        p.Dot(0, 0, 90);
        p.ArcS(0, 0, 250, 250, 150, 200, p.W(60));
        break;
    case EIcFolder:
        {
        TInt b[] = { -450, -300, -130, -300, -40, -190, 450, -190, 450, 330, -450, 330 };
        p.Line(b, 6, w, ETrue);
        break;
        }
    default:
        return;
        }
    if (!Fill(path, aCol))
        {
        // no smooth target: a plain mark so the button is still visible
        Ring(cx, cy, s / 3, aCol, Max(1, s / 12));
        }
    }

// ------------------------------------------------------------------ canvas
CUiCanvas* CUiCanvas::NewL(const TSize& aSize, TDisplayMode aMode, TBool aWs)
    {
    CUiCanvas* self = new (ELeave) CUiCanvas;
    CleanupStack::PushL(self);
    if (aWs) self->iBmp = new (ELeave) CWsBitmap(CCoeEnv::Static()->WsSession());
    else self->iBmp = new (ELeave) CFbsBitmap;
    User::LeaveIfError(self->iBmp->Create(aSize, aMode));
    self->iDev = CFbsBitmapDevice::NewL(self->iBmp);
    User::LeaveIfError(self->iDev->CreateContext(self->iGc));
    CleanupStack::Pop(self);
    return self;
    }

CUiCanvas::~CUiCanvas()
    {
    delete iGc;
    delete iDev;
    delete iBmp;
    }

// ------------------------------------------------------------------ text helpers
HBufC* UiFromUtf8L(const TDesC8& aUtf8)
    {
    HBufC* b = HBufC::NewL(aUtf8.Length() + 1);
    TPtr p = b->Des();
    if (CnvUtfConverter::ConvertToUnicodeFromUtf8(p, aUtf8) < 0)
        p.Copy(aUtf8);    // not UTF-8: take the bytes as Latin-1
    // drop control characters the fonts cannot draw (pys60 clean())
    TInt j = 0;
    for (TInt i = 0; i < p.Length(); i++)
        {
        TUint c = p[i];
        if (c < 32 || (c >= 0xD800 && c <= 0xDFFF)) continue;
        p[j++] = (TUint16)c;
        }
    p.SetLength(j);
    p.Trim();
    return b;
    }

HBufC* UiFromUtf8L(const char* aUtf8)
    {
    if (!aUtf8) return HBufC::NewL(0);
    return UiFromUtf8L(TPtrC8((const TUint8*)aUtf8, User::StringLength((const TUint8*)aUtf8)));
    }

void UiUtf8(const char* aUtf8, TDes& aOut)
    {
    aOut.Zero();
    if (!aUtf8) return;
    TPtrC8 in((const TUint8*)aUtf8, User::StringLength((const TUint8*)aUtf8));
    TBuf<256> tmp;
    if (CnvUtfConverter::ConvertToUnicodeFromUtf8(tmp, in.Left(256)) < 0) tmp.Copy(in.Left(256));
    aOut.Copy(tmp.Left(aOut.MaxLength()));
    }

void UiToUtf8(const TDesC& aText, char* aOut, TInt aCap)
    {
    if (aCap <= 0) return;
    TBuf8<512> b;
    if (CnvUtfConverter::ConvertFromUnicodeToUtf8(b, aText.Left(160)) < 0) b.Zero();
    TInt n = b.Length();
    if (n > aCap - 1) n = aCap - 1;
    // do not cut a character in half
    while (n > 0 && n < b.Length() && (b[n] & 0xC0) == 0x80) n--;
    Mem::Copy(aOut, b.Ptr(), n);
    aOut[n] = 0;
    }
