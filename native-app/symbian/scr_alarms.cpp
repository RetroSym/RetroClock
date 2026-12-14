// Alarms tab: the wake-up alarm on top, the other alarms below, + adds one.
// Each card: days (or Today / Tomorrow / Not scheduled), the time, an on/off switch;
// tapping a card opens it (days, label, delete).
#include "screens.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

enum { KIdNew = -1 };
enum { KPartNone = 0, KPartTime, KPartToggle, KPartCard, KPartDay, KPartLabel, KPartDelete, KPartAddWake };

class CAlarms : public CListScreen, public MTextOwner
    {
public:
    CAlarms(CClockView& aView) : CListScreen(aView), iOpen(0) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Alarms")); }
    TBool Fab() const { return ETrue; }
    void FabPressed();
    void TimePicked(TInt aId, TInt aHh, TInt aMm);
    void TextEntered(TInt aId, const TDesC& aText);
protected:
    TInt ContentHeight(TInt aW);
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea);
    void Tap(const TPoint& aPt);
private:
    // one pass over the layout: draws (aP != NULL) or finds what is at aHit
    TInt Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aPart, TInt& aId, TInt& aArg);
    TInt Card(TUiPainter* aP, TInt aW, TInt y, Alarm& a, const TPoint* aHit, TInt& aPart, TInt& aId, TInt& aArg);
    void Header(TUiPainter* aP, TInt y, TInt aIcon, const TDesC& aText);
    void Toggle(Alarm& a);
    void SetToast(const Alarm& a);
    TInt iOpen;             // id of the opened card, 0 none
    };

TInt CAlarms::ContentHeight(TInt aW)
    {
    TInt part, id, arg;
    return Layout(NULL, aW, 0, NULL, part, id, arg);
    }

void CAlarms::DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& /*aArea*/)
    {
    TInt part, id, arg;
    Layout(&aP, aW, aTop, NULL, part, id, arg);
    }

void CAlarms::Header(TUiPainter* aP, TInt y, TInt aIcon, const TDesC& aText)
    {
    if (!aP) return;
    TInt x = iView.U(20);
    if (aIcon != EIcNone)
        {
        aP->Icon(aIcon, x + iView.U(10), y + iView.U(24), iView.U(20), KUiFg);
        x += iView.U(30);
        }
    aP->Text(x, y + iView.U(14), aText, KUiFg, iView.U(16), ETrue);
    }

TInt CAlarms::Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aPart, TInt& aId, TInt& aArg)
    {
    aPart = KPartNone; aId = 0; aArg = 0;
    ClockState& s = iView.S();
    TInt y = aTop;
    Header(aP, y, EIcSun, _L("Wake up"));
    y += iView.U(46);
    Alarm* w = wakeAlarm(s);
    if (w)
        y = Card(aP, aW, y, *w, aHit, aPart, aId, aArg);
    else
        {
        // no wake-up alarm (deleted in the phone's Clock app): offer one
        TInt h = iView.U(64);
        TRect r(iView.U(12), y, aW - iView.U(12), y + h);
        if (aP)
            {
            aP->RFrame(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, iView.U(20), KUiLine, iView.U(1));
            aP->Icon(EIcPlus, r.iTl.iX + iView.U(28), r.Center().iY, iView.U(18), KUiSub);
            aP->Text(r.iTl.iX + iView.U(50), r.Center().iY - iView.U(9), _L("Set a wake-up alarm"), KUiSub, iView.U(15));
            }
        if (aHit && r.Contains(*aHit)) aPart = KPartAddWake;
        y += h + iView.U(10);
        }
    TInt idx[kMaxAlarms];
    TInt n = otherAlarms(s, idx);
    if (n)
        {
        y += iView.U(6);
        Header(aP, y, EIcNone, _L("Other"));
        y += iView.U(46);
        for (TInt i = 0; i < n; i++)
            y = Card(aP, aW, y, s.alarms[idx[i]], aHit, aPart, aId, aArg);
        }
    else if (aP)
        {
        y += iView.U(16);
        aP->TextCentre(aW / 2, y, _L("Tap + to add an alarm"), KUiDim, iView.U(14));
        y += iView.U(30);
        }
    return y - aTop + iView.U(100);     // room under the + button
    }

TInt CAlarms::Card(TUiPainter* aP, TInt aW, TInt y, Alarm& a, const TPoint* aHit, TInt& aPart, TInt& aId, TInt& aArg)
    {
    CClockView& v = iView;
    TBool open = iOpen == a.id;
    TInt h = v.U(122);
    TInt extra = open ? v.U(64) + v.U(52) + (a.wake ? 0 : v.U(52)) : 0;
    TRect r(v.U(12), y, aW - v.U(12), y + h + extra);
    TRect timeBox(r.iTl.iX + v.U(16), y + v.U(40), r.iTl.iX + v.U(200), y + v.U(104));
    TInt tx = r.iBr.iX - v.U(16) - v.U(52), ty = y + v.U(58);
    TRect tog = v.ToggleRect(tx, ty);
    tog.Grow(v.U(8), v.U(14));
    if (aP)
        {
        TUint32 bg = (a.wake && a.on) ? KUiWake : KUiCard;
        aP->RRect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, v.U(22), bg);
        // first line: label and days
        char db[64];
        Text dt(db, sizeof(db));
        fmtAlarmDays(a.days, a.on, v.Clock().NowLocal(), a.hh, a.mm, dt);
        TBuf<112> line;
        if (a.label[0])
            {
            TBuf<48> lb;
            Utf8(a.label, lb);
            line.Append(lb);
            line.Append(_L("  \x2022  "));
            }
        TBuf<64> days;
        Utf8(db, days);
        line.Append(days);
        aP->TextFit(r.iTl.iX + v.U(20), y + v.U(16), line, a.on ? KUiFg : KUiSub, v.U(14), r.Width() - v.U(80));
        aP->Icon(open ? EIcUp : EIcDown, r.iBr.iX - v.U(32), y + v.U(26), v.U(18), KUiSub);
        v.DrawTime(*aP, r.iTl.iX + v.U(18), y + v.U(50), a.hh, a.mm, v.U(46),
                   a.on ? kVfLight : kVfThin, a.on ? KUiFg : KUiDim, v.U(20));
        v.DrawToggle(*aP, tx, ty, a.on);
        }
    if (aHit && r.Contains(*aHit) && aPart == KPartNone)
        {
        aId = a.id;
        if (tog.Contains(*aHit)) aPart = KPartToggle;
        else if (timeBox.Contains(*aHit)) aPart = KPartTime;
        else aPart = KPartCard;
        }
    if (open)
        {
        TInt yy = y + h - v.U(4);
        // day chips: S M T W T F S (Sunday first, as on the phone's own clock)
        TInt cs = v.U(36);
        TInt gap = (r.Width() - v.U(32) - 7 * cs) / 6;
        for (TInt k = 0; k < 7; k++)
            {
            TInt wd = (k + 6) % 7;          // 6 = Sunday
            TInt bit = 1 << wd;
            TInt cx = r.iTl.iX + v.U(16) + k * (cs + gap) + cs / 2;
            TInt cy = yy + cs / 2 + v.U(8);
            TBool sel = (a.days & bit) != 0;
            if (aP)
                {
                if (sel) aP->Circle(cx, cy, cs / 2, KUiAcc);
                else aP->Ring(cx, cy, cs / 2, KUiLine, v.U(1));
                TBuf<2> l;
                Utf8(weekdayLetter(wd), l);
                aP->TextCentre(cx, cy - v.U(8), l, sel ? KUiOnAcc : KUiFg, v.U(14), ETrue);
                }
            TRect cr(cx - cs / 2 - gap / 2, cy - cs / 2 - v.U(6), cx + cs / 2 + gap / 2, cy + cs / 2 + v.U(6));
            if (aHit && cr.Contains(*aHit) && (aPart == KPartCard || aPart == KPartNone)) { aPart = KPartDay; aId = a.id; aArg = bit; }
            }
        yy += v.U(64);
        // label
        TRect lr(r.iTl.iX, yy, r.iBr.iX, yy + v.U(52));
        if (aP)
            {
            aP->Icon(EIcLabel, r.iTl.iX + v.U(32), lr.Center().iY, v.U(20), KUiSub);
            TBuf<48> lb;
            if (a.label[0]) Utf8(a.label, lb);
            else lb.Copy(_L("Add label"));
            aP->TextFit(r.iTl.iX + v.U(60), lr.Center().iY - v.U(9), lb, a.label[0] ? KUiFg : KUiSub, v.U(15), r.Width() - v.U(80));
            }
        if (aHit && lr.Contains(*aHit) && aPart == KPartCard) aPart = KPartLabel;
        yy += v.U(52);
        if (!a.wake)
            {
            TRect dr(r.iTl.iX, yy, r.iBr.iX, yy + v.U(52));
            if (aP)
                {
                aP->Icon(EIcTrash, r.iTl.iX + v.U(32), dr.Center().iY, v.U(20), KUiSub);
                aP->Text(r.iTl.iX + v.U(60), dr.Center().iY - v.U(9), _L("Delete"), KUiFg, v.U(15));
                }
            if (aHit && dr.Contains(*aHit) && aPart == KPartCard) aPart = KPartDelete;
            }
        }
    return r.iBr.iY + v.U(10);
    }

void CAlarms::SetToast(const Alarm& a)
    {
    if (!a.on) return;
    TInt64 now = iView.Clock().NowLocal();
    i64 when = nextOccurrence(now, a.hh, a.mm, a.days);
    char b[96];
    Text t(b, sizeof(b));
    fmtUntil(when - now, t);
    iView.ToastUtf8(b);
    }

void CAlarms::Toggle(Alarm& a)
    {
    a.on = !a.on;
    iView.Clock().AlarmEdited(a);
    SetToast(a);
    }

void CAlarms::Tap(const TPoint& aPt)
    {
    TInt part, id, arg;
    Layout(NULL, iArea.Width(), 0, &aPt, part, id, arg);
    ClockState& s = iView.S();
    if (part == KPartAddWake)
        {
        iView.PickTime(this, -2, 6, 0, _L("Wake up"));
        return;
        }
    Alarm* a = findAlarm(s, id);
    if (!a) return;
    switch (part)
        {
    case KPartToggle: Toggle(*a); break;
    case KPartTime: iView.PickTime(this, a->id, a->hh, a->mm, a->wake ? _L("Wake up") : _L("Alarm")); break;
    case KPartCard: iOpen = iOpen == a->id ? 0 : a->id; break;
    case KPartDay:
        a->days ^= arg;
        iView.Clock().AlarmEdited(*a);
        break;
    case KPartLabel:
        {
        TBuf<48> lb;
        Utf8(a->label, lb);
        iView.Push(NewTextPageL(iView, *this, a->id, _L("Label"), lb));
        break;
        }
    case KPartDelete:
        iOpen = 0;
        iView.Clock().DeleteAlarm(a->id);
        iView.Toast(_L("Alarm deleted"));
        break;
    default: break;
        }
    iView.Redraw();
    }

void CAlarms::FabPressed()
    {
    iView.PickTime(this, KIdNew, 7, 0, _L("New alarm"));
    }

void CAlarms::TimePicked(TInt aId, TInt aHh, TInt aMm)
    {
    ClockState& s = iView.S();
    Alarm* a;
    if (aId == KIdNew || aId == -2)
        {
        a = addAlarm(s, aHh, aMm);
        if (!a) { iView.Toast(_L("No room for more alarms")); return; }
        a->on = true;
        if (aId == -2) { a->wake = true; a->days = kEveryDay; }
        iOpen = a->id;
        }
    else
        {
        a = findAlarm(s, aId);
        if (!a) return;
        a->hh = aHh;
        a->mm = aMm;
        a->on = true;
        }
    iView.Clock().AlarmEdited(*a);
    SetToast(*a);
    iView.Redraw();
    }

void CAlarms::TextEntered(TInt aId, const TDesC& aText)
    {
    Alarm* a = findAlarm(iView.S(), aId);
    if (!a) return;
    UiToUtf8(aText, a->label, sizeof(a->label));
    iView.Clock().AlarmEdited(*a);
    }

} // namespace

CScreen* NewAlarmsL(CClockView& aView)
    {
    return new (ELeave) CAlarms(aView);
    }
