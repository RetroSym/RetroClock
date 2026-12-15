// The page of a ringing alarm: the whole screen, the time, the alarm's name, and Snooze and
// Stop. RetroClock opens it (and comes to the front) when one of its alarms rings; it goes
// away when the alarm is snoozed, stopped, or stops by itself (Settings > Silence after).
#include "screens.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

enum { KRingNone = 0, KRingSnooze, KRingStop };

class CRingPage : public CScreen
    {
public:
    CRingPage(CClockView& aView, TInt aAlarmId) : CScreen(aView), iId(aAlarmId), iPress(KRingNone) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Alarm")); }
    TBool Page() const { return ETrue; }
    TBool FullScreen() const { return ETrue; }
    TBool Live() const { return ETrue; }
    TBool Animate(TInt64 /*aNow*/) { return ETrue; }      // the pulse
    TInt RingAlarmId() const { return iId; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
private:
    void Buttons(const TRect& aArea, TRect& aSnooze, TRect& aStop) const;
    TInt iId;
    TInt iPress;
    TRect iArea;
    };

void CRingPage::Buttons(const TRect& aArea, TRect& aSnooze, TRect& aStop) const
    {
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt bh = v.U(64);
    TInt by = aArea.iBr.iY - v.U(56) - bh;
    TInt half = (w - v.U(32) - v.U(14)) / 2;
    aSnooze.SetRect(v.U(16), by, v.U(16) + half, by + bh);
    aStop.SetRect(w - v.U(16) - half, by, w - v.U(16), by + bh);
    }

void CRingPage::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt cx = w / 2;
    Alarm* a = findAlarm(v.S(), iId);
    // the alarm's name
    TBuf<kLabelCap> name;
    if (a && a->label[0]) Utf8(a->label, name);
    else name.Copy(a && a->wake ? _L("Wake up") : _L("Alarm"));
    aP.TextCentre(cx, aArea.iTl.iY + v.U(70), name, KUiSub, v.U(20));
    // the time now
    Civil c;
    civilFromSecs(v.Clock().NowLocal(), c);
    TInt th = v.U(92);
    TInt tw = v.TimeWidth(aP, c.h, c.mi, th, v.U(30));
    v.DrawTime(aP, cx - tw / 2, aArea.iTl.iY + v.U(112), c.h, c.mi, th, kVfRegular, KUiFg, v.U(30));
    char db[32];
    Text dt(db, sizeof(db));
    fmtDate(c, dt);
    TBuf<32> date;
    Utf8(db, date);
    aP.TextCentre(cx, aArea.iTl.iY + v.U(220), date, KUiSub, v.U(17));
    // a bell with rings going out from it
    TInt by = aArea.iTl.iY + v.U(380);
    TInt ms = (TInt)((v.Now() / 1000) % 1800);
    for (TInt k = 0; k < 2; k++)
        {
        TInt t = (ms + k * 900) % 1800;                  // 0..1799
        TInt r = v.U(56) + v.U(60) * t / 1800;
        TInt fade = 500 - 500 * t / 1800;               // permille of the lilac
        aP.Ring(cx, by, r, UiBlend(KUiBg, KUiAcc, fade), v.U(2));
        }
    aP.Circle(cx, by, v.U(56), KUiPill);
    aP.Icon(EIcAlarm, cx, by, v.U(48), KUiAcc);
    // Snooze and Stop
    TRect sn, st;
    Buttons(aArea, sn, st);
    TBuf<24> snooze;
    snooze.Copy(_L("Snooze "));
    snooze.AppendNum(v.S().snoozeMin);
    snooze.Append(_L(" min"));
    v.DrawPill(aP, sn, snooze, iPress == KRingSnooze ? UiBlend(KUiCard2, 0xFFFFFF, 80) : KUiCard2, KUiFg, v.U(17));
    v.DrawPill(aP, st, _L("Stop"), iPress == KRingStop ? UiBlend(KUiAcc, 0xFFFFFF, 120) : KUiAcc, KUiOnAcc, v.U(18));
    }

void CRingPage::Touch(TInt aType, const TPoint& aPt, TInt64 /*aT*/)
    {
    TRect sn, st;
    Buttons(iArea, sn, st);
    sn.Grow(iView.U(4), iView.U(10));
    st.Grow(iView.U(4), iView.U(10));
    TInt hit = sn.Contains(aPt) ? KRingSnooze : (st.Contains(aPt) ? KRingStop : KRingNone);
    if (aType != ETouchUp) { iPress = hit; iView.Redraw(); return; }
    TInt was = iPress;
    iPress = KRingNone;
    iView.Redraw();
    if (hit != was || hit == KRingNone) return;
    CClockView& v = iView;
    // either call ends the ring, and the view closes this page: only locals after it
    if (hit == KRingSnooze) v.Clock().Snooze();
    else v.Clock().Dismiss();
    }

} // namespace

CScreen* NewRingPageL(CClockView& aView, TInt aAlarmId)
    {
    return new (ELeave) CRingPage(aView, aAlarmId);
    }
