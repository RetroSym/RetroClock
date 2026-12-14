// Bedtime tab: the schedule (bedtime and the wake-up alarm, with the sleep it gives),
// the bedtime days, the wake-up alarm's switch and a bedtime reminder.
#include "screens.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

enum { KPickBed = 1, KPickWake = 2 };
enum { KHitNone = 0, KHitBedTime, KHitWakeTime, KHitDay, KHitWakeToggle, KHitRemToggle, KHitRemWhen };

class CBedtime : public CListScreen
    {
public:
    CBedtime(CClockView& aView) : CListScreen(aView) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Bedtime")); }
    void TimePicked(TInt aId, TInt aHh, TInt aMm);
protected:
    TInt ContentHeight(TInt aW);
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea);
    void Tap(const TPoint& aPt);
private:
    TInt Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aArg);
    void Row(TUiPainter* aP, TInt aW, TInt y, const TDesC& aTitle, const TDesC& aSub, TBool aOn);
    };

TInt CBedtime::ContentHeight(TInt aW)
    {
    TInt arg;
    return Layout(NULL, aW, 0, NULL, arg);
    }

void CBedtime::DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& /*aArea*/)
    {
    TInt arg;
    Layout(&aP, aW, aTop, NULL, arg);
    }

void CBedtime::Row(TUiPainter* aP, TInt aW, TInt y, const TDesC& aTitle, const TDesC& aSub, TBool aOn)
    {
    if (!aP) return;
    CClockView& v = iView;
    aP->TextFit(v.U(24), y + v.U(12), aTitle, KUiFg, v.U(17), aW - v.U(110));
    aP->TextFit(v.U(24), y + v.U(37), aSub, KUiSub, v.U(14), aW - v.U(110));
    v.DrawToggle(*aP, aW - v.U(24) - v.U(52), y + v.U(16), aOn);
    }

TInt CBedtime::Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aArg)
    {
    CClockView& v = iView;
    ClockState& s = v.S();
    Bedtime& b = s.bed;
    Alarm* w = wakeAlarm(s);
    TInt hit = KHitNone;
    aArg = 0;
    TInt y = aTop + v.U(8);
    // schedule card
    TRect card(v.U(12), y, aW - v.U(12), y + v.U(176));
    TRect bedBox(card.iTl.iX, card.iTl.iY + v.U(44), card.Center().iX, card.iTl.iY + v.U(128));
    TRect wakeBox(card.Center().iX, bedBox.iTl.iY, card.iBr.iX, bedBox.iBr.iY);
    if (aP)
        {
        aP->RRect(card.iTl.iX, card.iTl.iY, card.iBr.iX, card.iBr.iY, v.U(22), KUiCard);
        aP->Text(card.iTl.iX + v.U(20), card.iTl.iY + v.U(16), _L("Schedule"), KUiFg, v.U(16), ETrue);
        aP->Rect(card.Center().iX, bedBox.iTl.iY + v.U(8), card.Center().iX + v.U(1), bedBox.iBr.iY - v.U(8), KUiLine);
        TRect* boxes[2] = { &bedBox, &wakeBox };
        for (TInt i = 0; i < 2; i++)
            {
            TRect& bx = *boxes[i];
            TInt x = bx.iTl.iX + v.U(20);
            aP->Icon(i ? EIcSun : EIcMoon, x + v.U(8), bx.iTl.iY + v.U(12), v.U(14), KUiSub);
            aP->Text(x + v.U(22), bx.iTl.iY + v.U(4), i ? _L("WAKE UP") : _L("BEDTIME"), KUiSub, v.U(12), ETrue);
            if (i && !w)
                aP->Text(x, bx.iTl.iY + v.U(40), _L("Not set"), KUiDim, v.U(18));
            else
                {
                TInt hh = i ? w->hh : b.hh, mm = i ? w->mm : b.mm;
                TBool on = i ? w->on : b.days != 0;
                v.DrawTime(*aP, x, bx.iTl.iY + v.U(34), hh, mm, v.U(32), kVfLight, on ? KUiFg : KUiDim, v.U(15));
                }
            }
        // "7 hours of sleep · Bedtime in 2 hr 5 min"
        TBuf<96> line;
        char tb[64];
        if (w)
            {
            Text t(tb, sizeof(tb));
            fmtSleep(sleepMinutes(b.hh, b.mm, w->hh, w->mm), t);
            Utf8(tb, line);
            }
        TInt64 now = v.Clock().NowLocal();
        i64 nb = nextBedtime(b, now);
        if (nb)
            {
            Text t(tb, sizeof(tb));
            t.add("Bedtime ");
            fmtIn(nb - now, t);
            TBuf<48> more;
            Utf8(tb, more);
            if (line.Length()) line.Append(_L("  \x2022  "));
            line.Append(more);
            }
        aP->TextFit(card.iTl.iX + v.U(20), card.iBr.iY - v.U(36), line, KUiSub, v.U(14), card.Width() - v.U(40));
        }
    if (aHit && bedBox.Contains(*aHit)) hit = KHitBedTime;
    if (aHit && wakeBox.Contains(*aHit)) hit = KHitWakeTime;
    y = card.iBr.iY + v.U(16);
    // bedtime days
    if (aP) aP->Text(v.U(24), y, _L("Bedtime days"), KUiFg, v.U(16));
    y += v.U(32);
    TInt cs = v.U(38);
    TInt gap = (aW - v.U(48) - 7 * cs) / 6;
    for (TInt k = 0; k < 7; k++)
        {
        TInt wd = (k + 6) % 7;
        TInt bit = 1 << wd;
        TInt cx = v.U(24) + k * (cs + gap) + cs / 2, cy = y + cs / 2;
        TBool sel = (b.days & bit) != 0;
        if (aP)
            {
            if (sel) aP->Circle(cx, cy, cs / 2, KUiAcc);
            else aP->Ring(cx, cy, cs / 2, KUiLine, v.U(1));
            TBuf<2> l;
            Utf8(weekdayLetter(wd), l);
            aP->TextCentre(cx, cy - v.U(8), l, sel ? KUiOnAcc : KUiFg, v.U(14), ETrue);
            }
        TRect cr(cx - cs / 2 - gap / 2, y - v.U(6), cx + cs / 2 + gap / 2, y + cs + v.U(6));
        if (aHit && cr.Contains(*aHit)) { hit = KHitDay; aArg = bit; }
        }
    y += cs + v.U(16);
    if (aP) aP->Rect(v.U(16), y, aW - v.U(16), y + v.U(1), KUiLine);
    y += v.U(8);
    // wake-up alarm
    {
    TBuf<64> sub;
    if (w)
        {
        char tb[64];
        Text t(tb, sizeof(tb));
        fmtClockLine(w->hh, w->mm, s.h24, t);
        t.add(", ");
        if (w->days) fmtDays(w->days, t); else t.add("once");
        Utf8(tb, sub);
        }
    else sub.Copy(_L("Tap to set one"));
    Row(aP, aW, y, _L("Wake-up alarm"), sub, w && w->on);
    TRect tr(0, y, aW, y + v.U(64));
    if (aHit && tr.Contains(*aHit)) hit = w ? KHitWakeToggle : KHitWakeTime;
    y += v.U(64);
    }
    // bedtime reminder
    {
    TBuf<64> sub;
    if (b.beforeMin) sub.Format(_L("%d min before bedtime"), b.beforeMin);
    else sub.Copy(_L("At bedtime"));
    Row(aP, aW, y, _L("Bedtime reminder"), sub, b.reminder);
    TRect tr(aW - v.U(100), y, aW, y + v.U(64));
    TRect wr(0, y, aW - v.U(100), y + v.U(64));
    if (aHit && tr.Contains(*aHit)) hit = KHitRemToggle;
    if (aHit && wr.Contains(*aHit)) hit = KHitRemWhen;
    y += v.U(64);
    }
    if (aP)
        aP->Wrap(_L("The reminder and the wake-up alarm ring through the phone's own alarms, also when this app is closed."),
                 v.U(24), y + v.U(12), aW - v.U(48), v.U(14), KUiDim, 4, EFalse, 0, ETrue);
    y += v.U(90);
    if (aHit) aArg = (hit << 8) | (aArg & 0xFF);
    return y - aTop;
    }

void CBedtime::Tap(const TPoint& aPt)
    {
    TInt arg;
    Layout(NULL, iArea.Width(), 0, &aPt, arg);
    TInt hit = arg >> 8, bit = arg & 0xFF;
    ClockState& s = iView.S();
    Bedtime& b = s.bed;
    Alarm* w = wakeAlarm(s);
    switch (hit)
        {
    case KHitBedTime: iView.PickTime(this, KPickBed, b.hh, b.mm, _L("Bedtime")); break;
    case KHitWakeTime: iView.PickTime(this, KPickWake, w ? w->hh : 6, w ? w->mm : 0, _L("Wake up")); break;
    case KHitDay:
        b.days ^= bit;
        iView.Clock().BedtimeEdited();
        break;
    case KHitWakeToggle:
        if (w) { w->on = !w->on; iView.Clock().AlarmEdited(*w); }
        break;
    case KHitRemToggle:
        b.reminder = !b.reminder;
        iView.Clock().BedtimeEdited();
        if (b.reminder && !b.days) iView.Toast(_L("Choose bedtime days for the reminder"));
        break;
    case KHitRemWhen:
        b.beforeMin = b.beforeMin == 0 ? 15 : b.beforeMin == 15 ? 30 : b.beforeMin == 30 ? 60 : 0;
        iView.Clock().BedtimeEdited();
        break;
    default: break;
        }
    iView.Redraw();
    }

void CBedtime::TimePicked(TInt aId, TInt aHh, TInt aMm)
    {
    ClockState& s = iView.S();
    if (aId == KPickBed)
        {
        s.bed.hh = aHh;
        s.bed.mm = aMm;
        iView.Clock().BedtimeEdited();
        }
    else
        {
        Alarm* w = wakeAlarm(s);
        if (!w)
            {
            w = addAlarm(s, aHh, aMm);
            if (!w) { iView.Toast(_L("No room for more alarms")); return; }
            w->wake = true;
            w->days = kEveryDay;
            }
        w->hh = aHh;
        w->mm = aMm;
        w->on = true;
        iView.Clock().AlarmEdited(*w);
        }
    iView.Redraw();
    }

} // namespace

CScreen* NewBedtimeL(CClockView& aView)
    {
    return new (ELeave) CBedtime(aView);
    }
