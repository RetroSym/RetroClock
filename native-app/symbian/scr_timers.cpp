// Timers tab: a keypad to type a time (with 1m 5m 10m 15m shortcuts) when there are no
// timers or after +, else a grid of round timer cards: label, ring, time left,
// +1:00 or reset on the left, start / pause on the right, X to remove.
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
    TInt CardW(TInt aW) const { return (aW - iView.U(36)) / 2; }
    TInt CardH() const { return iView.U(214); }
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

TInt CTimers::KeyAt(const TPoint& aPt, const TRect& aArea) const
    {
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt top = aArea.iTl.iY;
    // chips
    TInt cy = top + v.U(96), ch = v.U(36), cw = v.U(64), cg = v.U(12);
    TInt cx0 = (w - 4 * cw - 3 * cg) / 2;
    for (TInt i = 0; i < 4; i++)
        {
        TRect r(cx0 + i * (cw + cg), cy, cx0 + i * (cw + cg) + cw, cy + ch);
        if (r.Contains(aPt)) return 20 + i;
        }
    // keys: 4 rows of 3
    TInt ky = cy + ch + v.U(16);
    TInt bottom = aArea.iBr.iY - v.U(90);
    TInt kh = (bottom - ky) / 4;
    TInt kw = v.U(100), kg = v.U(10);
    TInt kx0 = (w - 3 * kw - 2 * kg) / 2;
    static const TInt KKeys[12] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0, 11 };
    for (TInt i = 0; i < 12; i++)
        {
        TInt row = i / 3, col = i % 3;
        TRect r(kx0 + col * (kw + kg), ky + row * kh + v.U(4), kx0 + col * (kw + kg) + kw, ky + (row + 1) * kh - v.U(4));
        if (r.Contains(aPt)) return KKeys[i];
        }
    // start, cancel
    TInt s = v.U(64);
    TRect st(w / 2 - s / 2, aArea.iBr.iY - v.U(78), w / 2 + s / 2, aArea.iBr.iY - v.U(78) + s);
    if (iEntry.count() && st.Contains(aPt)) return 30;
    TRect cancel(v.U(16), st.iTl.iY, w / 2 - s / 2 - v.U(16), st.iBr.iY);
    if (iView.S().timerCount && cancel.Contains(aPt)) return 31;
    return -1;
    }

void CTimers::DrawKeypad(TUiPainter& aP, const TRect& aArea)
    {
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt top = aArea.iTl.iY;
    // display: 00h 00m 00s, typed digits bright
    TInt dh = v.U(50);
    TInt n = iEntry.count();
    TInt vals[3] = { iEntry.hh(), iEntry.mm(), iEntry.ss() };
    _LIT(KH, "h"); _LIT(KM, "m"); _LIT(KS, "s");
    const TDesC* unit[3] = { &KH, &KM, &KS };
    TInt uw = v.U(22), fw = TUiPainter::DigitsWidth("00", dh), gap = v.U(10);
    TInt x = (w - 3 * (fw + uw) - 2 * gap) / 2;
    TInt y = top + v.U(18);
    for (TInt f = 0; f < 3; f++)
        {
        for (TInt d = 0; d < 2; d++)
            {
            TInt pos = f * 2 + d;               // 0..5 from the left
            TBool typed = pos >= 6 - n;
            TInt digit = d ? vals[f] % 10 : vals[f] / 10;
            char s[2] = { (char)('0' + digit), 0 };
            TInt dx = d ? fw - TUiPainter::DigitsWidth("0", dh) : 0;
            aP.Digits(x + dx, y, s, dh, kVfLight, typed ? KUiAcc : KUiDim);
            }
        aP.Text(x + fw + v.U(3), y + dh - v.U(20), *unit[f], n > 4 - 2 * f ? KUiAcc : KUiDim, v.U(20));
        x += fw + uw + gap;
        }
    aP.Rect(v.U(24), top + v.U(82), w - v.U(24), top + v.U(83), KUiLine);
    // chips
    for (TInt i = 0; i < 4; i++)
        {
        TInt cy = top + v.U(96), ch = v.U(36), cw = v.U(64), cg = v.U(12);
        TInt cx0 = (w - 4 * cw - 3 * cg) / 2;
        TRect c(cx0 + i * (cw + cg), cy, cx0 + i * (cw + cg) + cw, cy + ch);
        TBuf<8> t;
        t.Format(_L("%dm"), KChipMin[i]);
        aP.RRect(c.iTl.iX, c.iTl.iY, c.iBr.iX, c.iBr.iY, v.U(10), iKeyDown == 20 + i ? KUiLine : KUiCard2);
        aP.TextCentre(c.Center().iX, c.Center().iY - v.U(8), t, KUiFg, v.U(15));
        }
    // keys
    for (TInt k = 0; k <= 11; k++)
        {
        // find the key's box by probing its centre position from the layout
        TInt ky = top + v.U(96) + v.U(36) + v.U(16);
        TInt kh = (aArea.iBr.iY - v.U(90) - ky) / 4;
        TInt kw = v.U(100), kg = v.U(10);
        TInt kx0 = (w - 3 * kw - 2 * kg) / 2;
        static const TInt KPos[12] = { 10, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11 };   // key -> slot
        TInt slot = KPos[k];
        TInt row = slot / 3, col = slot % 3;
        TRect b(kx0 + col * (kw + kg), ky + row * kh + v.U(4), kx0 + col * (kw + kg) + kw, ky + (row + 1) * kh - v.U(4));
        TUint32 bg = k == 11 ? KUiPill : KUiCard2;
        if (iKeyDown == k) bg = UiBlend(bg, 0xFFFFFF, 120);
        aP.RRect(b.iTl.iX, b.iTl.iY, b.iBr.iX, b.iBr.iY, b.Height() / 2, bg);
        if (k == 11) aP.Icon(EIcBackspace, b.Center().iX, b.Center().iY, v.U(24), KUiFg);
        else
            {
            const char* s = k == 10 ? "00" : 0;
            char one[2] = { (char)('0' + k), 0 };
            if (!s) s = one;
            TInt h = v.U(24);
            TInt tw = TUiPainter::DigitsWidth(s, h);
            aP.Digits(b.Center().iX - tw / 2, b.Center().iY - h / 2, s, h, kVfRegular, KUiFg);
            }
        }
    // start
    TInt s = v.U(64);
    TInt sy = aArea.iBr.iY - v.U(78);
    if (iEntry.count())
        {
        aP.RRect(w / 2 - s / 2, sy, w / 2 + s / 2, sy + s, v.U(20), iKeyDown == 30 ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc);
        aP.Icon(EIcPlay, w / 2, sy + s / 2, v.U(26), KUiOnAcc);
        }
    if (iView.S().timerCount)
        aP.TextCentre((w / 2 - s / 2) / 2, sy + s / 2 - v.U(9), _L("Cancel"), KUiAcc, v.U(16), ETrue);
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
    TInt x = iView.U(12) + (i % 2) * (cw + iView.U(12));
    TInt y = aTop + iView.U(8) + (i / 2) * (CardH() + iView.U(12));
    return TRect(x, y, x + cw, y + CardH());
    }

TInt CTimers::ContentHeight(TInt /*aW*/)
    {
    TInt rows = (iView.S().timerCount + 1) / 2;
    return iView.U(8) + rows * (CardH() + iView.U(12)) + iView.U(100);
    }

TInt CTimers::HitCard(const TRect& c, const TPoint& aPt) const
    {
    CClockView& v = iView;
    if (!c.Contains(aPt)) return KHitNone;
    if (aPt.iY < c.iTl.iY + v.U(44))
        return aPt.iX > c.iBr.iX - v.U(48) ? KHitClose : KHitLabel;
    if (aPt.iY > c.iBr.iY - v.U(60))
        return aPt.iX < c.Center().iX ? KHitLeft : KHitRight;
    return KHitCard;
    }

void CTimers::DrawCard(TUiPainter& aP, const TRect& c, Timer& t, TInt64 aNow)
    {
    CClockView& v = iView;
    TBool ringing = timerRinging(t, aNow);
    TBool running = t.state == kTimerRunning && !ringing;
    aP.RRect(c.iTl.iX, c.iTl.iY, c.iBr.iX, c.iBr.iY, v.U(22), ringing ? KUiWake : KUiCard);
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
    aP.TextFit(c.iTl.iX + v.U(16), c.iTl.iY + v.U(14), name, ringing ? KUiFg : KUiSub, v.U(13), c.Width() - v.U(60));
    aP.Icon(EIcClose, c.iBr.iX - v.U(24), c.iTl.iY + v.U(22), v.U(16), KUiSub);
    // ring
    TInt cx = c.Center().iX, cy = c.iTl.iY + v.U(104), r = v.U(56), rw = v.U(6);
    aP.Ring(cx, cy, r + rw / 2, KUiCard2, rw);
    TInt pm = (TInt)(timerProgress(t, aNow) * 1000.0f + 0.5f);
    if (ringing) aP.Ring(cx, cy, r + rw / 2, KUiRing, rw);
    else if (pm > 0) aP.Arc(cx, cy, r, rw, pm, KUiRing);
    char b[24];
    Text tt(b, sizeof(b));
    fmtTimer(timerLeft(t, aNow), tt);
    TInt dh = tt.len() > 6 ? v.U(22) : v.U(28);
    TInt tw = TUiPainter::DigitsWidth(b, dh);
    aP.Digits(cx - tw / 2, cy - dh / 2, b, dh, kVfLight, KUiFg);
    // buttons
    TInt by = c.iBr.iY - v.U(52);
    if (running || ringing)
        {
        TRect lb(c.iTl.iX + v.U(12), by, c.Center().iX - v.U(4), by + v.U(40));
        v.DrawPill(aP, lb, _L("+1:00"), KUiCard2, KUiFg, v.U(14));
        }
    else if (t.leftMs < t.totalMs)
        {
        aP.Circle(c.iTl.iX + v.U(40), by + v.U(20), v.U(20), KUiCard2);
        aP.Icon(EIcReset, c.iTl.iX + v.U(40), by + v.U(20), v.U(18), KUiFg);
        }
    TInt bx = c.iBr.iX - v.U(40);
    if (ringing)
        {
        aP.RRect(bx - v.U(28), by, bx + v.U(28), by + v.U(40), v.U(20), KUiStop);
        aP.Rect(bx - v.U(7), by + v.U(13), bx + v.U(7), by + v.U(27), KUiOnStop);
        }
    else
        {
        aP.RRect(bx - v.U(28), by, bx + v.U(28), by + v.U(40), v.U(20), KUiAcc);
        aP.Icon(running ? EIcPause : EIcPlay, bx, by + v.U(20), v.U(18), KUiOnAcc);
        }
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
            else timerReset(t);
            iView.Clock().TimerEdited(t);
            break;
        case KHitRight:
            if (ringing) timerReset(t);
            else if (running) timerPause(t, now);
            else timerStart(t, now);
            iView.Clock().TimerEdited(t);
            break;
        default:
            if (ringing) { timerReset(t); iView.Clock().TimerEdited(t); }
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
