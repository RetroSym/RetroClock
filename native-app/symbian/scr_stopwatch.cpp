// Stopwatch tab: the time inside a ring (a dot goes round once a minute), the laps under
// it (newest first, scrolls), and Start / Stop / Lap / Reset.
#include <e32math.h>
#include "screens.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

enum { KBtnNone = 0, KBtnMain, KBtnSide };

class CStopwatch : public CScreen
    {
public:
    CStopwatch(CClockView& aView) : CScreen(aView), iDown(KBtnNone), iLapDrag(EFalse) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Stopwatch")); }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    TBool Live() const { return iView.S().sw.running; }
    TBool Animate(TInt64 aNow) { return iLaps.Step(aNow); }
private:
    void Layout(const TRect& aArea, TPoint& aCentre, TInt& aR, TRect& aLaps, TRect& aMain, TRect& aSide) const;
    TInt Button(const TPoint& aPt) const;
    TRect iArea;
    TInt iDown;
    TScroller iLaps;
    TBool iLapDrag;
    TPoint iDownPt;
    };

void CStopwatch::Layout(const TRect& aArea, TPoint& aCentre, TInt& aR, TRect& aLaps, TRect& aMain, TRect& aSide) const
    {
    CClockView& v = iView;
    TInt w = aArea.Width();
    TBool laps = v.S().sw.laps > 0;
    aR = laps ? v.U(96) : v.U(128);
    aCentre = TPoint(w / 2, aArea.iTl.iY + (laps ? v.U(112) : v.U(170)));
    TInt by = aArea.iBr.iY - v.U(84);
    aLaps.SetRect(v.U(12), aCentre.iY + aR + v.U(16), w - v.U(12), by - v.U(10));
    const Stopwatch& s = v.S().sw;
    TBool started = s.running || s.accMs > 0;
    if (!started)
        {
        aMain.SetRect(w / 2 - v.U(84), by, w / 2 + v.U(84), by + v.U(60));
        aSide = TRect();
        }
    else
        {
        // side button (Lap / Reset) on the left, the main one (Stop / Start) on the right
        aSide.SetRect(v.U(24), by, w / 2 - v.U(8), by + v.U(60));
        aMain.SetRect(w / 2 + v.U(8), by, w - v.U(24), by + v.U(60));
        }
    }

void CStopwatch::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    Stopwatch& s = v.S().sw;
    TInt64 now = v.Clock().NowUtcMs();
    i64 el = swElapsed(s, now);
    TPoint c;
    TInt r;
    TRect lapBox, mainB, sideB;
    Layout(aArea, c, r, lapBox, mainB, sideB);
    // ring with a dot going round once a minute
    TInt rw = v.U(4);
    aP.Ring(c.iX, c.iY, r + rw / 2, KUiCard2, rw);
    if (el > 0)
        {
        TInt pm = (TInt)((el % 60000) / 60);
        TReal a = (TReal)pm * 2 * 3.14159265358979 / 1000.0, sn = 0, cs = 0;
        Math::Sin(sn, a);
        Math::Cos(cs, a);
        aP.Circle(c.iX + (TInt)(r * sn), c.iY - (TInt)(r * cs), v.U(7), KUiRing);
        }
    char b[24];
    Text t(b, sizeof(b));
    fmtStopwatch(el, t);
    TInt dh = r * 2 * 34 / 256;
    if (t.len() > 8) dh = dh * 8 / 10;
    TInt tw = TUiPainter::DigitsWidth(b, dh);
    aP.Digits(c.iX - tw / 2, c.iY - dh / 2, b, dh, kVfThin, KUiFg);
    // laps, newest first
    if (s.laps)
        {
        TInt rh = v.U(44);
        iLaps.SetMax(s.laps * rh - lapBox.Height());
        aP.SetClip(lapBox);
        TInt y = lapBox.iTl.iY - iLaps.Pos();
        for (TInt i = s.laps - 1; i >= 0; i--, y += rh)
            {
            if (y + rh < lapBox.iTl.iY || y > lapBox.iBr.iY) continue;
            aP.RRect(lapBox.iTl.iX, y + v.U(3), lapBox.iBr.iX, y + rh - v.U(3), v.U(19), KUiCard);
            char nb[8];
            Text nt(nb, sizeof(nb));
            nt.num(i + 1, 2);
            TInt lh = v.U(16);
            aP.Digits(lapBox.iTl.iX + v.U(18), y + (rh - lh) / 2, nb, lh, kVfRegular, KUiSub);
            Text lt(b, sizeof(b));
            fmtStopwatch(swLapTime(s, i), lt);
            TInt lw = TUiPainter::DigitsWidth(b, lh);
            aP.Digits(lapBox.Center().iX - lw / 2 + v.U(8), y + (rh - lh) / 2, b, lh, kVfRegular, KUiFg);
            Text tot(b, sizeof(b));
            fmtStopwatch(s.lapTotal[i], tot);
            lw = TUiPainter::DigitsWidth(b, lh);
            aP.Digits(lapBox.iBr.iX - v.U(18) - lw, y + (rh - lh) / 2, b, lh, kVfRegular, KUiSub);
            }
        aP.NoClip();
        }
    // buttons
    TBool started = s.running || s.accMs > 0;
    if (s.running)
        {
        v.DrawPill(aP, mainB, _L("Stop"), iDown == KBtnMain ? UiBlend(KUiStop, 0xFFFFFF, 200) : KUiStop, KUiOnStop, v.U(17));
        v.DrawPill(aP, sideB, _L("Lap"), iDown == KBtnSide ? KUiLine : KUiCard2, KUiFg, v.U(17));
        }
    else
        {
        v.DrawPill(aP, mainB, _L("Start"), iDown == KBtnMain ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc, KUiOnAcc, v.U(17));
        if (started) v.DrawPill(aP, sideB, _L("Reset"), iDown == KBtnSide ? KUiLine : KUiCard2, KUiFg, v.U(17));
        }
    }

TInt CStopwatch::Button(const TPoint& aPt) const
    {
    TPoint c;
    TInt r;
    TRect lapBox, mainB, sideB;
    Layout(iArea, c, r, lapBox, mainB, sideB);
    if (mainB.Contains(aPt)) return KBtnMain;
    if (!sideB.IsEmpty() && sideB.Contains(aPt)) return KBtnSide;
    return KBtnNone;
    }

void CStopwatch::Touch(TInt aType, const TPoint& aPt, TInt64 aT)
    {
    Stopwatch& s = iView.S().sw;
    if (aType == ETouchDown)
        {
        iDown = Button(aPt);
        iDownPt = aPt;
        iLapDrag = EFalse;
        if (iDown == KBtnNone && s.laps) { iLaps.Down(aT, aPt.iY); iLapDrag = ETrue; }
        }
    else if (aType == ETouchMove)
        {
        if (iLapDrag) iLaps.Drag(aT, aPt.iY);
        else if (Button(aPt) != iDown) iDown = KBtnNone;
        }
    else
        {
        if (iLapDrag) iLaps.Up(aT, aPt.iY);
        TInt b = Button(aPt);
        if (b != KBtnNone && b == iDown)
            {
            TInt64 now = iView.Clock().NowUtcMs();
            if (b == KBtnMain)
                {
                if (s.running) swStop(s, now);
                else swStart(s, now);
                }
            else if (s.running)
                {
                if (!swLap(s, now)) iView.Toast(_L("No room for more laps"));
                iLaps.SetPos(0);
                }
            else swReset(s);
            iView.Clock().Save();
            }
        iDown = KBtnNone;
        }
    iView.Redraw();
    }

} // namespace

CScreen* NewStopwatchL(CClockView& aView)
    {
    return new (ELeave) CStopwatch(aView);
    }
