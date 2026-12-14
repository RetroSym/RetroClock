// Timers tab: a keypad to type a time (with 1m 5m 10m 15m shortcuts) when there are no
// timers or after +, else a grid of round timer cards: label, ring with the time left
// (tap it to start / pause), +1:00 or Reset under it, X to remove.
#include "screens.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

enum { KHitNone = 0, KHitClose, KHitLeft, KHitRight, KHitLabel, KHitCard };

class CTimers : public CListScreen, public MTextOwner
    {
public:
    CTimers(CClockView& aView) : CListScreen(aView), iKeypad(EFalse), iKeyDown(-1) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Timers")); }
    TBool Fab() const { return !KeypadShown(); }
    void FabPressed() { iEntry.clear(); iKeypad = ETrue; iView.Redraw(); }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    void Activated() { if (!iView.S().timerCount) iKeypad = EFalse; }
    void TextEntered(TInt aId, const TDesC& aText);
protected:
    TInt ContentHeight(TInt aW);
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea);
    void Tap(const TPoint& aPt);
private:
    TBool KeypadShown() const { return iKeypad || iView.S().timerCount == 0; }
    // keypad
    void DrawKeypad(TUiPainter& aP, const TRect& aArea);
    TInt KeyAt(const TPoint& aPt, const TRect& aArea) const;
    void KeyPressed(TInt aKey);
    // cards
    TInt CardW(TInt aW) const { return (aW - iView.U(24)) / 2; }
    TInt CardH() const { return iView.U(240); }
    TRect CardRect(TInt aW, TInt i, TInt aTop) const;
    TInt HitCard(const TRect& aCard, const TPoint& aPt) const;
    void DrawCard(TUiPainter& aP, const TRect& aCard, Timer& t, TInt64 aNow);
    TBool iKeypad;
    TimerEntry iEntry;
    TInt iKeyDown;
    };

// ------------------------------------------------------------------ keypad
// keys: 0..9 digits, 10 "00", 11 backspace, 20..23 chips, 30 start, 31 cancel
static const TInt KChipMin[4] = { 1, 5, 10, 15 };

// layout of the keypad page, top to bottom: the 00 00 00 display with Hours / Minutes /
// Seconds under it, four chips, Start (Cancel beside it when there are timers), then the
// keys as plain digits in 4 rows of 3
struct TKeypadLayout
    {
    TInt iDispY, iDispH, iLabelY, iColW, iColX0;
    TRect iChip[4];
    TRect iStart, iCancel;
    TInt iKeyY, iKeyH, iKeyW, iKeyX0;
    };

static void KeypadLayout(CClockView& v, const TRect& aArea, TBool aCancel, TKeypadLayout& l)
    {
    TInt w = aArea.Width();
    TInt top = aArea.iTl.iY;
    TInt m = v.U(20);
    l.iDispY = top + v.U(10);
    l.iDispH = v.U(54);
    l.iLabelY = l.iDispY + l.iDispH + v.U(6);
    l.iColW = (w - 2 * m) / 3;
    l.iColX0 = m;
    TInt cy = l.iLabelY + v.U(30), ch = v.U(44), cg = v.U(10);
    TInt cw = (w - 2 * m - 3 * cg) / 4;
    for (TInt i = 0; i < 4; i++)
        l.iChip[i].SetRect(m + i * (cw + cg), cy, m + i * (cw + cg) + cw, cy + ch);
    TInt sy = cy + ch + v.U(12), sh = v.U(52);
    if (aCancel)
        {
        l.iCancel.SetRect(m, sy, w / 2 - cg / 2, sy + sh);
        l.iStart.SetRect(w / 2 + cg / 2, sy, w - m, sy + sh);
        }
    else
        {
        l.iCancel = TRect();
        l.iStart.SetRect(m, sy, w - m, sy + sh);
        }
    l.iKeyY = sy + sh + v.U(6);
    l.iKeyH = (aArea.iBr.iY - v.U(4) - l.iKeyY) / 4;
    l.iKeyW = (w - 2 * m) / 3;
    l.iKeyX0 = m;
    }

TInt CTimers::KeyAt(const TPoint& aPt, const TRect& aArea) const
    {
    TKeypadLayout l;
    KeypadLayout(iView, aArea, iView.S().timerCount > 0, l);
    for (TInt i = 0; i < 4; i++) if (l.iChip[i].Contains(aPt)) return 20 + i;
    if (l.iStart.Contains(aPt)) return iEntry.count() ? 30 : -1;
    if (!l.iCancel.IsEmpty() && l.iCancel.Contains(aPt)) return 31;
    static const TInt KKeys[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 11 };
    if (aPt.iY < l.iKeyY || aPt.iX < l.iKeyX0) return -1;
    TInt row = (aPt.iY - l.iKeyY) / l.iKeyH, col = (aPt.iX - l.iKeyX0) / l.iKeyW;
    if (row > 3 || col > 2) return -1;
    return KKeys[row * 3 + col];
    }

void CTimers::DrawKeypad(TUiPainter& aP, const TRect& aArea)
    {
    CClockView& v = iView;
    TKeypadLayout l;
    KeypadLayout(v, aArea, v.S().timerCount > 0, l);
    // display: 00 00 00, typed digits bright
    TInt n = iEntry.count();
    TInt vals[3] = { iEntry.hh(), iEntry.mm(), iEntry.ss() };
    _LIT(KH, "Hours"); _LIT(KM, "Minutes"); _LIT(KS, "Seconds");
    const TDesC* unit[3] = { &KH, &KM, &KS };
    TInt dh = l.iDispH;
    TInt fw = TUiPainter::DigitsWidth("00", dh);
    for (TInt f = 0; f < 3; f++)
        {
        TInt cx = l.iColX0 + f * l.iColW + l.iColW / 2;
        TInt x = cx - fw / 2;
        for (TInt d = 0; d < 2; d++)
            {
            TInt pos = f * 2 + d;               // 0..5 from the left
            TBool typed = pos >= 6 - n;
            TInt digit = d ? vals[f] % 10 : vals[f] / 10;
            char s[2] = { (char)('0' + digit), 0 };
            TInt dx = d ? fw - TUiPainter::DigitsWidth("0", dh) : 0;
            aP.Digits(x + dx, l.iDispY, s, dh, kVfRegular, typed ? KUiAcc : KUiDim);
            }
        aP.TextCentre(cx, l.iLabelY, *unit[f], n > 4 - 2 * f ? KUiFg : KUiSub, v.U(14));
        }
    // chips
    for (TInt i = 0; i < 4; i++)
        {
        TRect& c = l.iChip[i];
        TBuf<8> t;
        t.Format(_L("%dm"), KChipMin[i]);
        aP.RRect(c.iTl.iX, c.iTl.iY, c.iBr.iX, c.iBr.iY, c.Height() / 2, iKeyDown == 20 + i ? KUiLine : KUiCard2);
        aP.TextCentre(c.Center().iX, c.Center().iY - v.U(9), t, KUiFg, v.U(16));
        }
    // start (and cancel)
    TBool can = n > 0;
    TUint32 sbg = can ? (iKeyDown == 30 ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc) : KUiCard2;
    v.DrawPill(aP, l.iStart, _L("Start"), sbg, can ? KUiOnAcc : KUiDim, v.U(18));
    if (!l.iCancel.IsEmpty())
        v.DrawPill(aP, l.iCancel, _L("Cancel"), iKeyDown == 31 ? KUiLine : KUiCard2, KUiFg, v.U(18));
    // keys: plain digits; a soft circle shows the pressed one
    static const TInt KKeys[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 11 };
    for (TInt i = 0; i < 12; i++)
        {
        TInt k = KKeys[i];
        TInt cx = l.iKeyX0 + (i % 3) * l.iKeyW + l.iKeyW / 2;
        TInt cy = l.iKeyY + (i / 3) * l.iKeyH + l.iKeyH / 2;
        if (iKeyDown == k)
            aP.RRect(cx - v.U(40), cy - l.iKeyH / 2 + v.U(3), cx + v.U(40), cy + l.iKeyH / 2 - v.U(3), l.iKeyH / 2 - v.U(3), KUiCard2);
        if (k == 11) aP.Icon(EIcBackspace, cx, cy, v.U(26), KUiFg);
        else
            {
            const char* s = k == 10 ? "00" : 0;
            char one[2] = { (char)('0' + k), 0 };
            if (!s) s = one;
            TInt h = v.U(26);
            TInt tw = TUiPainter::DigitsWidth(s, h);
            aP.Digits(cx - tw / 2, cy - h / 2, s, h, kVfRegular, KUiFg);
            }
        }
    }

void CTimers::KeyPressed(TInt aKey)
    {
    if (aKey >= 0 && aKey <= 9) iEntry.push(aKey);
    else if (aKey == 10) iEntry.push00();
    else if (aKey == 11) iEntry.pop();
    else if (aKey >= 20 && aKey <= 23) iEntry.set((i64)KChipMin[aKey - 20] * 60);
    else if (aKey == 31) { iKeypad = EFalse; iEntry.clear(); }
    else if (aKey == 30)
        {
        i64 secs = iEntry.seconds();
        if (secs <= 0) return;
        Timer* t = addTimer(iView.S(), secs * 1000);
        if (!t) { iView.Toast(_L("No room for more timers")); return; }
        timerStart(*t, iView.Clock().NowUtcMs());
        iView.Clock().TimerEdited(*t);
        iEntry.clear();
        iKeypad = EFalse;
        iScroll.SetPos(iScroll.Max() + 10000);      // the new card is last
        }
    iView.Redraw();
    }

void CTimers::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    if (KeypadShown()) DrawKeypad(aP, aArea);
    else CListScreen::Draw(aP, aArea);
    }

void CTimers::Touch(TInt aType, const TPoint& aPt, TInt64 aT)
    {
    if (!KeypadShown()) { CListScreen::Touch(aType, aPt, aT); return; }
    TInt k = KeyAt(aPt, iArea);
    if (aType != ETouchUp) { iKeyDown = k; iView.Redraw(); return; }
    TInt was = iKeyDown;
    iKeyDown = -1;
    if (k >= 0 && k == was) KeyPressed(k);
    iView.Redraw();
    }

// ------------------------------------------------------------------ cards
TRect CTimers::CardRect(TInt aW, TInt i, TInt aTop) const
    {
    TInt cw = CardW(aW);
    TInt x = iView.U(8) + (i % 2) * (cw + iView.U(8));
    TInt y = aTop + iView.U(4) + (i / 2) * (CardH() + iView.U(8));
    return TRect(x, y, x + cw, y + CardH());
    }

TInt CTimers::ContentHeight(TInt /*aW*/)
    {
    TInt rows = (iView.S().timerCount + 1) / 2;
    return iView.U(4) + rows * (CardH() + iView.U(8)) + iView.U(84);
    }

TInt CTimers::HitCard(const TRect& c, const TPoint& aPt) const
    {
    CClockView& v = iView;
    if (!c.Contains(aPt)) return KHitNone;
    if (aPt.iY < c.iTl.iY + v.U(44))
        return aPt.iX > c.iBr.iX - v.U(48) ? KHitClose : KHitLabel;
    if (aPt.iY > c.iBr.iY - v.U(50)) return KHitLeft;
    return KHitRight;           // the ring: start / pause (stop when ringing)
    }

// card: label and X on top, the ring with the time and a play / pause sign inside it,
// and +1:00 (running) or Reset (paused part way) under it
void CTimers::DrawCard(TUiPainter& aP, const TRect& c, Timer& t, TInt64 aNow)
    {
    CClockView& v = iView;
    TBool ringing = timerRinging(t, aNow);
    TBool running = t.state == kTimerRunning && !ringing;
    aP.RRect(c.iTl.iX, c.iTl.iY, c.iBr.iX, c.iBr.iY, v.U(24), ringing ? KUiWake : KUiCard);
    // label or "5m timer"
    TBuf<48> name;
    if (ringing) name.Copy(_L("Time's up"));
    else if (t.label[0]) Utf8(t.label, name);
    else
        {
        char b[32];
        Text tx(b, sizeof(b));
        fmtTimerName(t.totalMs, tx);
        Utf8(b, name);
        }
    aP.TextFit(c.iTl.iX + v.U(14), c.iTl.iY + v.U(14), name, KUiFg, v.U(15), c.Width() - v.U(56));
    aP.Icon(EIcClose, c.iBr.iX - v.U(22), c.iTl.iY + v.U(24), v.U(16), KUiFg);
    // ring
    TInt rw = v.U(5);
    TInt r = Min(c.Width() / 2 - v.U(16), v.U(62));
    TInt cx = c.Center().iX, cy = c.iTl.iY + v.U(46) + r;
    aP.Ring(cx, cy, r, KUiCard2, rw);
    TInt pm = (TInt)(timerProgress(t, aNow) * 1000.0f + 0.5f);
    if (ringing) aP.Ring(cx, cy, r, KUiRing, rw);
    else if (pm > 0) aP.Arc(cx, cy, r - rw / 2, rw, pm, KUiRing);
    char b[24];
    Text tt(b, sizeof(b));
    fmtTimer(timerLeft(t, aNow), tt);
    TInt dh = tt.len() > 6 ? v.U(22) : v.U(29);
    TInt tw = TUiPainter::DigitsWidth(b, dh);
    aP.Digits(cx - tw / 2, cy - dh / 2 - v.U(6), b, dh, kVfLight, KUiFg);
    TInt iy = cy + v.U(30);
    if (ringing) aP.Rect(cx - v.U(8), iy - v.U(8), cx + v.U(8), iy + v.U(8), KUiFg);
    else aP.Icon(running ? EIcPause : EIcPlay, cx, iy, v.U(22), KUiFg);
    // under the ring
    TRect pb(cx - v.U(46), c.iBr.iY - v.U(46), cx + v.U(46), c.iBr.iY - v.U(12));
    if (running || ringing)
        v.DrawPill(aP, pb, _L("+1:00"), KUiCard2, KUiFg, v.U(15));
    else if (t.leftMs < t.totalMs)
        v.DrawPill(aP, pb, _L("Reset"), KUiCard2, KUiFg, v.U(15), EIcReset);
    }

void CTimers::DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& /*aArea*/)
    {
    ClockState& s = iView.S();
    TInt64 now = iView.Clock().NowUtcMs();
    for (TInt i = 0; i < s.timerCount; i++)
        DrawCard(aP, CardRect(aW, i, aTop), s.timers[i], now);
    }

void CTimers::Tap(const TPoint& aPt)
    {
    ClockState& s = iView.S();
    TInt64 now = iView.Clock().NowUtcMs();
    for (TInt i = 0; i < s.timerCount; i++)
        {
        TRect c = CardRect(iArea.Width(), i, 0);
        TInt hit = HitCard(c, aPt);
        if (hit == KHitNone) continue;
        Timer& t = s.timers[i];
        TBool ringing = timerRinging(t, now);
        TBool running = t.state == kTimerRunning && !ringing;
        switch (hit)
            {
        case KHitClose:
            iView.Clock().DeleteTimer(t.id);
            break;
        case KHitLabel:
            {
            TBuf<48> lb;
            Utf8(t.label, lb);
            iView.Push(NewTextPageL(iView, *this, t.id, _L("Label"), lb));
            break;
            }
        case KHitLeft:
            if (running || ringing) timerAddMinute(t, now);
            else if (t.leftMs < t.totalMs) timerReset(t);
            else break;
            iView.Clock().TimerEdited(t);
            break;
        case KHitRight:
            if (ringing) timerReset(t);
            else if (running) timerPause(t, now);
            else timerStart(t, now);
            iView.Clock().TimerEdited(t);
            break;
        default:
            break;
            }
        break;
        }
    iView.Redraw();
    }

void CTimers::TextEntered(TInt aId, const TDesC& aText)
    {
    Timer* t = findTimer(iView.S(), aId);
    if (!t) return;
    UiToUtf8(aText, t->label, sizeof(t->label));
    iView.Clock().Save();
    }

} // namespace

CScreen* NewTimersL(CClockView& aView)
    {
    return new (ELeave) CTimers(aView);
    }
