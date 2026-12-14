// Stopwatch tab: the time, the laps under it (cards, scroll), and Start / Stop, Reset
// and Lap as wide buttons.
#include <e32math.h>
#include "screens.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

enum { KBtnNone = 0, KBtnMain, KBtnReset, KBtnLap };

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
    void Layout(const TRect& aArea, TRect& aLaps, TRect& aMain, TRect& aReset, TRect& aLap) const;
    TInt Button(const TPoint& aPt) const;
    TBool Started() const { const Stopwatch& s = iView.S().sw; return s.running || s.accMs > 0; }
    TRect iArea;
    TInt iDown;
    TScroller iLaps;
    TBool iLapDrag;
    TPoint iDownPt;
    };

// big time on top, laps as small cards under it, then three wide buttons stacked at the
// bottom (Start / Stop, Reset, Lap), like the phone's own clock app
void CStopwatch::Layout(const TRect& aArea, TRect& aLaps, TRect& aMain, TRect& aReset, TRect& aLap) const
    {
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt x1 = v.U(16), x2 = w - v.U(16);
    TInt y = aArea.iBr.iY - v.U(12);
    aLap.SetRect(x1, y - v.U(56), x2, y);
    y -= v.U(56) + v.U(8);
    aReset.SetRect(x1, y - v.U(56), x2, y);
    y -= v.U(56) + v.U(8);
    aMain.SetRect(x1, y - v.U(76), x2, y);
    if (!Started()) { aReset = TRect(); aLap = TRect(); }
    aLaps.SetRect(x1, aArea.iTl.iY + v.U(104), x2, aMain.iTl.iY - v.U(8));
    }

void CStopwatch::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    Stopwatch& s = v.S().sw;
    TInt64 now = v.Clock().NowUtcMs();
    i64 el = swElapsed(s, now);
    TRect lapBox, mainB, resetB, lapB;
    Layout(aArea, lapBox, mainB, resetB, lapB);
    TInt w = aArea.Width();
    // the time: as big as fits the width
    char b[24];
    Text t(b, sizeof(b));
    fmtStopwatch(el, t);
    TInt dh = v.U(58);
    TInt maxW = w - v.U(40);
    TInt tw = TUiPainter::DigitsWidth(b, dh);
    if (tw > maxW) { dh = dh * maxW / tw; tw = TUiPainter::DigitsWidth(b, dh); }
    aP.Digits((w - tw) / 2, aArea.iTl.iY + v.U(24) + (v.U(58) - dh) / 2, b, dh, kVfRegular, Started() ? KUiFg : KUiSub);
    // laps: cards of three lines (number, lap time, total), oldest first, three a row
    if (s.laps)
        {
        TInt gap = v.U(10);
        TInt cw = (lapBox.Width() - 2 * gap) / 3, ch = v.U(76);
        TInt rows = (s.laps + 2) / 3;
        iLaps.SetMax(rows * (ch + gap) - gap - lapBox.Height());
        aP.SetClip(lapBox);
        TInt lh = v.U(13);
        for (TInt i = 0; i < s.laps; i++)
            {
            TInt x = lapBox.iTl.iX + (i % 3) * (cw + gap);
            TInt y = lapBox.iTl.iY - iLaps.Pos() + (i / 3) * (ch + gap);
            if (y + ch < lapBox.iTl.iY || y > lapBox.iBr.iY) continue;
            aP.RFrame(x, y, x + cw, y + ch, v.U(16), KUiLine, v.U(1));
            TInt cx = x + cw / 2;
            char nb[8];
            Text nt(nb, sizeof(nb));
            nt.num(i + 1, 2);
            TInt lw = TUiPainter::DigitsWidth(nb, lh);
            aP.Digits(cx - lw / 2, y + v.U(12), nb, lh, kVfRegular, KUiSub);
            Text lt(b, sizeof(b));
            fmtStopwatch(swLapTime(s, i), lt);
            lw = TUiPainter::DigitsWidth(b, lh);
            aP.Digits(cx - lw / 2, y + v.U(32), b, lh, kVfRegular, KUiFg);
            Text tot(b, sizeof(b));
            fmtStopwatch(s.lapTotal[i], tot);
            lw = TUiPainter::DigitsWidth(b, lh);
            aP.Digits(cx - lw / 2, y + v.U(52), b, lh, kVfRegular, KUiSub);
            }
        aP.NoClip();
        }
    // buttons
    TInt fs = v.U(19);
    if (s.running)
        v.DrawPill(aP, mainB, _L("Stop"), iDown == KBtnMain ? UiBlend(KUiStop, 0xFFFFFF, 200) : KUiStop, KUiOnStop, fs);
    else
        v.DrawPill(aP, mainB, _L("Start"), iDown == KBtnMain ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc, KUiOnAcc, fs);
    if (Started())
        {
        v.DrawPill(aP, resetB, _L("Reset"), iDown == KBtnReset ? KUiLine : KUiCard2, KUiFg, fs);
        v.DrawPill(aP, lapB, _L("Lap"), iDown == KBtnLap ? KUiLine : KUiCard2, s.running ? KUiFg : KUiDim, fs);
        }
    }

TInt CStopwatch::Button(const TPoint& aPt) const
    {
    TRect lapBox, mainB, resetB, lapB;
    Layout(iArea, lapBox, mainB, resetB, lapB);
    if (mainB.Contains(aPt)) return KBtnMain;
    if (!resetB.IsEmpty() && resetB.Contains(aPt)) return KBtnReset;
    if (!lapB.IsEmpty() && lapB.Contains(aPt) && iView.S().sw.running) return KBtnLap;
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
            else if (b == KBtnLap)
                {
                if (!swLap(s, now)) iView.Toast(_L("No room for more laps"));
                iLaps.SetPos(iLaps.Max() + 10000);      // the new lap is last
                }
            else { swReset(s); iLaps.SetPos(0); }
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
