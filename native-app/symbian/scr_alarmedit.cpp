// The alarm editor (opened from an alarm's card, and right after + adds one) and the
// alarm sound page. The editor works on a copy: Save sends it to the phone's alarm
// service, the back arrow leaves the alarm as it was.
#include "screens.h"
#include "tones.h"
#include "../core/ctime.h"

using namespace gl;

namespace {

// "Rings in 8 hr 50 min", "Rings in 25 min", "Rings in 3 days"
void UntilText(CClockView& v, const Alarm& a, TDes& aOut)
    {
    aOut.Zero();
    if (!a.on) { aOut.Copy(_L("Alarm is off")); return; }
    TInt64 now = v.Clock().NowLocal();
    TInt64 secs = nextOccurrence(now, a.hh, a.mm, a.days) - now;
    TInt mins = (TInt)((secs + 59) / 60);
    aOut.Copy(_L("Rings in "));
    if (mins >= 48 * 60) { aOut.AppendNum(mins / (24 * 60)); aOut.Append(_L(" days")); return; }
    TInt h = mins / 60, m = mins % 60;
    if (h) { aOut.AppendNum(h); aOut.Append(_L(" hr")); }
    if (m || !h) { if (h) aOut.Append(' '); aOut.AppendNum(m); aOut.Append(_L(" min")); }
    }

// ------------------------------------------------------------------ editor
enum { KEdNone = 0, KEdTime, KEdToggle, KEdDay, KEdName, KEdSound, KEdDelete, KEdSave };

class CAlarmEditor : public CScreen, public MTextOwner
    {
public:
    CAlarmEditor(CClockView& aView, const Alarm& aAlarm, TBool aNew)
        : CScreen(aView), iA(aAlarm), iNew(aNew), iPress(KEdNone), iPressArg(0) {}
    void Title(TDes& aOut) const
        {
        if (iA.wake) aOut.Copy(_L("Wake-up alarm"));
        else aOut.Copy(iNew ? _L("New alarm") : _L("Edit alarm"));
        }
    TBool Page() const { return ETrue; }
    TBool Live() const { return EFalse; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    void TimePicked(TInt aId, TInt aHh, TInt aMm);
    void TextEntered(TInt aId, const TDesC& aText);
private:
    struct TLay
        {
        TRect time, edit, status, toggle, days[7], name, sound, del, save;
        TInt dayBit[7];
        TInt toggleX, toggleY;
        };
    void Layout(TUiPainter* aP, TLay& k);
    TInt HitAt(const TPoint& aPt, TInt& aArg);
    void Row(TUiPainter& aP, const TRect& r, TInt aIcon, const TDesC& aTitle, const TDesC& aValue, TBool aPressed);
    void Save();
    TRect iArea;
    Alarm iA;
    TBool iNew;
    TInt iPress, iPressArg;
    };

void CAlarmEditor::Layout(TUiPainter* aP, TLay& k)
    {
    CClockView& v = iView;
    TInt w = iArea.Width();
    TInt y = iArea.iTl.iY + v.U(14);
    // the time, big, and an Edit button beside it
    TInt th = v.U(60);
    TInt tw = aP ? v.TimeWidth(*aP, iA.hh, iA.mm, th, v.U(24)) : v.U(190);
    k.time.SetRect(v.U(16), y - v.U(6), v.U(24) + tw + v.U(8), y + th + v.U(6));
    TInt ex = Min(v.U(24) + tw + v.U(18), w - v.U(100));
    k.edit.SetRect(ex, y + th / 2 - v.U(20), ex + v.U(84), y + th / 2 + v.U(20));
    y += th + v.U(22);
    // on / off, and when it rings
    k.status.SetRect(0, y, w, y + v.U(48));
    k.toggleX = w - v.U(76);
    k.toggleY = y + v.U(8);
    k.toggle = v.ToggleRect(k.toggleX, k.toggleY);
    k.toggle.Grow(v.U(12), v.U(10));
    y += v.U(58);
    // days, in the phone's week order
    TInt cs = v.U(40);
    TInt gap = (w - v.U(40) - 7 * cs) / 6;
    TInt first = v.FirstWeekday();
    for (TInt i = 0; i < 7; i++)
        {
        TInt wd = (first + i) % 7;          // 0 Monday .. 6 Sunday
        k.dayBit[i] = 1 << wd;
        TInt x = v.U(20) + i * (cs + gap);
        k.days[i].SetRect(x, y, x + cs, y + cs);
        }
    y += cs + v.U(22);
    // name and sound
    TInt rh = v.U(68);
    k.name.SetRect(v.U(12), y, w - v.U(12), y + rh);
    y += rh + v.U(8);
    k.sound.SetRect(v.U(12), y, w - v.U(12), y + rh);
    // Delete and Save at the bottom
    TInt by = iArea.iBr.iY - v.U(72);
    TInt bh = v.U(52);
    if (iA.wake || iNew)
        {
        // the wake-up alarm stays (it can be switched off); a new alarm needs no Delete
        k.del = TRect();
        k.save.SetRect(v.U(16), by, w - v.U(16), by + bh);
        }
    else
        {
        TInt half = (w - v.U(32) - v.U(12)) / 2;
        k.del.SetRect(v.U(16), by, v.U(16) + half, by + bh);
        k.save.SetRect(w - v.U(16) - half, by, w - v.U(16), by + bh);
        }
    }

void CAlarmEditor::Row(TUiPainter& aP, const TRect& r, TInt aIcon, const TDesC& aTitle, const TDesC& aValue, TBool aPressed)
    {
    CClockView& v = iView;
    aP.RRect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, v.U(18), aPressed ? KUiCard2 : KUiCard);
    TInt cy = r.Center().iY;
    aP.Icon(aIcon, r.iTl.iX + v.U(28), cy, v.U(22), KUiSub);
    aP.Text(r.iTl.iX + v.U(56), r.iTl.iY + v.U(12), aTitle, KUiFg, v.U(16));
    aP.TextFit(r.iTl.iX + v.U(56), r.iTl.iY + v.U(37), aValue, KUiSub, v.U(14), r.Width() - v.U(100));
    aP.Icon(EIcChevron, r.iBr.iX - v.U(24), cy, v.U(16), KUiDim);
    }

void CAlarmEditor::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    TLay k;
    Layout(&aP, k);
    // time + Edit
    if (iPress == KEdTime)
        aP.RRect(k.time.iTl.iX, k.time.iTl.iY, k.time.iBr.iX, k.time.iBr.iY, v.U(14), KUiCard2);
    v.DrawTime(aP, v.U(24), k.time.iTl.iY + v.U(6), iA.hh, iA.mm, v.U(60), kVfRegular,
               iA.on ? KUiFg : KUiSub, v.U(24));
    v.DrawPill(aP, k.edit, _L("Edit"), iPress == KEdTime ? UiBlend(KUiPill, 0xFFFFFF, 120) : KUiPill, KUiAcc, v.U(15));
    // status + switch
    TBuf<96> st;
    UntilText(v, iA, st);
    aP.TextFit(v.U(24), k.status.iTl.iY + v.U(14), st, iA.on ? KUiFg : KUiSub, v.U(15), k.toggleX - v.U(36));
    v.DrawToggle(aP, k.toggleX, k.toggleY, iA.on);
    // days
    for (TInt i = 0; i < 7; i++)
        {
        TRect& r = k.days[i];
        TBool sel = (iA.days & k.dayBit[i]) != 0;
        TPoint c = r.Center();
        TInt rad = r.Width() / 2;
        if (sel) aP.Circle(c.iX, c.iY, rad, KUiAcc);
        else aP.Ring(c.iX, c.iY, rad, KUiLine, v.U(1));
        TInt wd = 0;
        while ((1 << wd) != k.dayBit[i]) wd++;
        TBuf<2> l;
        Utf8(weekdayLetter(wd), l);
        aP.TextCentre(c.iX, c.iY - v.U(9), l, sel ? KUiOnAcc : KUiFg, v.U(15), ETrue);
        }
    // name and sound
    TBuf<kLabelCap> nm;
    if (iA.label[0]) Utf8(iA.label, nm);
    else nm.Copy(_L("None"));
    Row(aP, k.name, EIcLabel, _L("Alarm name"), nm, iPress == KEdName);
    TBuf<KMaxFileName> tone;
    v.Tones().CurrentName(tone);
    Row(aP, k.sound, EIcBell, _L("Sound"), tone, iPress == KEdSound);
    // buttons
    if (k.del.Width())
        v.DrawPill(aP, k.del, _L("Delete"), iPress == KEdDelete ? KUiCard2 : KUiCard, KUiErr, v.U(16));
    v.DrawPill(aP, k.save, _L("Save"), iPress == KEdSave ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc, KUiOnAcc, v.U(16));
    }

TInt CAlarmEditor::HitAt(const TPoint& aPt, TInt& aArg)
    {
    TLay k;
    Layout(NULL, k);
    aArg = 0;
    if (k.edit.Contains(aPt) || k.time.Contains(aPt)) return KEdTime;
    if (k.toggle.Contains(aPt) || k.status.Contains(aPt)) return KEdToggle;
    for (TInt i = 0; i < 7; i++)
        {
        TRect r = k.days[i];
        r.Grow(iView.U(4), iView.U(8));
        if (r.Contains(aPt)) { aArg = k.dayBit[i]; return KEdDay; }
        }
    if (k.name.Contains(aPt)) return KEdName;
    if (k.sound.Contains(aPt)) return KEdSound;
    if (k.del.Width() && k.del.Contains(aPt)) return KEdDelete;
    if (k.save.Contains(aPt)) return KEdSave;
    return KEdNone;
    }

void CAlarmEditor::Touch(TInt aType, const TPoint& aPt, TInt64 /*aT*/)
    {
    TInt arg;
    TInt hit = HitAt(aPt, arg);
    if (aType == ETouchDown) { iPress = hit; iPressArg = arg; iView.Redraw(); return; }
    if (aType == ETouchMove)
        {
        if (hit != iPress || arg != iPressArg) { iPress = KEdNone; iView.Redraw(); }
        return;
        }
    TInt was = iPress;
    iPress = KEdNone;
    iView.Redraw();
    if (hit != was || arg != iPressArg) return;
    switch (hit)
        {
    case KEdTime:
        iView.PickTime(this, iA.id, iA.hh, iA.mm, iA.wake ? _L("Wake up") : _L("Alarm"));
        break;
    case KEdToggle:
        iA.on = !iA.on;
        break;
    case KEdDay:
        iA.days ^= arg;
        break;
    case KEdName:
        {
        TBuf<kLabelCap> lb;
        Utf8(iA.label, lb);
        iView.Push(NewTextPageL(iView, *this, iA.id, _L("Alarm name"), lb));
        break;
        }
    case KEdSound:
        iView.Push(NewSoundPageL(iView));
        break;
    case KEdDelete:
        {
        TInt id = iA.id;
        CClockView& v = iView;
        v.Pop();                        // deletes this page: only locals after this
        v.Clock().DeleteAlarm(id);
        v.Toast(_L("Alarm deleted"));
        return;
        }
    case KEdSave:
        Save();
        return;
    default:
        break;
        }
    }

void CAlarmEditor::Save()
    {
    CClockView& v = iView;
    Alarm* a = findAlarm(v.S(), iA.id);
    if (a)
        {
        a->hh = iA.hh;
        a->mm = iA.mm;
        a->days = iA.days;
        a->on = iA.on;
        Mem::Copy(a->label, iA.label, sizeof(a->label));
        v.Clock().AlarmEdited(*a);
        TBuf<96> st;
        if (a->on) { UntilText(v, *a, st); v.Toast(st); }
        else v.Toast(_L("Alarm is off"));
        }
    v.Pop();                            // deletes this page: nothing after this
    }

void CAlarmEditor::TimePicked(TInt /*aId*/, TInt aHh, TInt aMm)
    {
    iA.hh = aHh;
    iA.mm = aMm;
    iA.on = true;
    iView.Redraw();
    }

void CAlarmEditor::TextEntered(TInt /*aId*/, const TDesC& aText)
    {
    UiToUtf8(aText, iA.label, sizeof(iA.label));
    }

// ------------------------------------------------------------------ alarm sound
class CSoundPage : public CListScreen
    {
public:
    CSoundPage(CClockView& aView) : CListScreen(aView), iPressed(-9), iShown(-1) {}
    ~CSoundPage() { iView.Tones().StopPreview(); }
    void Title(TDes& aOut) const { aOut.Copy(_L("Alarm sound")); }
    TBool Page() const { return ETrue; }
    TBool Animate(TInt64 aNow)
        {
        TBool more = CListScreen::Animate(aNow);
        // the preview stops by itself: keep drawing until it has
        TInt p = iView.Tones().Previewing();
        if (p != iShown) { iShown = p; more = ETrue; }
        return more || p >= 0;
        }
protected:
    TInt ContentHeight(TInt aW) { TInt hit; return Layout(NULL, aW, 0, NULL, hit); }
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& /*aArea*/)
        {
        TInt hit;
        Layout(&aP, aW, aTop, NULL, hit);
        }
    void Pressed(const TPoint& aPt)
        {
        TInt hit;
        Layout(NULL, iArea.Width(), 0, &aPt, hit);
        iPressed = hit;
        }
    void Tap(const TPoint& aPt);
private:
    enum { KHitNone = -9, KHitSettings = -2 };
    // draws (aP) or finds the row at aHit (content coordinates): a tone index, KHitSettings
    TInt Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aOut);
    TInt Section(TUiPainter* aP, TInt y, const TDesC& aTitle);
    TInt iPressed;
    TInt iShown;
    };

TInt CSoundPage::Section(TUiPainter* aP, TInt y, const TDesC& aTitle)
    {
    if (aP) aP->Text(iView.U(24), y + iView.U(12), aTitle, KUiAcc, iView.U(14), ETrue);
    return y + iView.U(42);
    }

TInt CSoundPage::Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aOut)
    {
    CClockView& v = iView;
    CTones& t = v.Tones();
    aOut = KHitNone;
    TInt y = aTop + v.U(6);
    TInt tw = aW - v.U(48);
    TInt pressed = iPressY >= 0 ? iPressed : KHitNone;
    TInt step = v.U(20);
    if (aP) y += step * aP->Wrap(_L("Your phone rings every alarm with one tone."),
                                 v.U(24), y, tw, v.U(14), KUiSub, 3, EFalse, step, ETrue);
    else y += step;
    if (!t.CanSet())
        {
        y += v.U(4);
        _LIT(KOnly, "Only the phone's Clock app can change it: tap a sound here to hear it, then choose it in Clock settings.");
        if (aP) y += step * aP->Wrap(KOnly, v.U(24), y, tw, v.U(14), KUiSub, 4, EFalse, step, ETrue);
        else y += step * 3;
        y += v.U(12);
        TRect b(v.U(24), y, v.U(24) + v.U(200), y + v.U(44));
        if (aP) v.DrawPill(*aP, b, _L("Open Clock settings"), pressed == KHitSettings ? KUiCard2 : KUiPill, KUiAcc, v.U(15));
        if (aHit && b.Contains(*aHit)) aOut = KHitSettings;
        y += v.U(44);
        }
    y += v.U(16);
    TInt rh = v.U(60);
    TInt cur = t.CurrentIdx();
    TInt playing = t.Previewing();
    for (TInt pass = 0; pass < 2; pass++)
        {
        TBool builtin = pass == 1;
        TBool any = EFalse;
        for (TInt i = 0; i < t.Count(); i++) if (t.Builtin(i) == builtin) any = ETrue;
        if (!any) continue;
        y = Section(aP, y, builtin ? _L("Device sounds") : _L("Your sounds"));
        for (TInt i = 0; i < t.Count(); i++)
            {
            if (t.Builtin(i) != builtin) continue;
            TRect r(0, y, aW, y + rh);
            if (aP)
                {
                if (pressed == i) aP->Rect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, KUiCard);
                TInt cy = r.Center().iY;
                TBool on = playing == i;
                aP->Circle(v.U(44), cy, v.U(20), on ? KUiAcc : KUiCard2);
                aP->Icon(on ? EIcPause : EIcBell, v.U(44), cy, v.U(18), on ? KUiOnAcc : KUiFg);
                TBuf<KMaxFileName> nm;
                t.Name(i, nm);
                aP->TextFit(v.U(80), cy - v.U(10), nm, KUiFg, v.U(16), aW - v.U(140));
                if (i == cur) aP->Icon(EIcCheck, aW - v.U(36), cy, v.U(20), KUiAcc);
                }
            if (aHit && r.Contains(*aHit)) aOut = i;
            y += rh;
            }
        y += v.U(8);
        }
    if (!t.Count())
        {
        if (aP) aP->Text(v.U(24), y, _L("No sound files found on the phone"), KUiDim, v.U(15));
        y += v.U(40);
        }
    return y - aTop + v.U(24);
    }

void CSoundPage::Tap(const TPoint& aPt)
    {
    TInt hit;
    Layout(NULL, iArea.Width(), 0, &aPt, hit);
    iPressed = KHitNone;
    CTones& t = iView.Tones();
    if (hit == KHitSettings)
        {
        if (t.OpenClockSettings() != KErrNone) iView.Toast(_L("Couldn't open Clock settings"));
        iView.Redraw();
        return;
        }
    if (hit < 0) { iView.Redraw(); return; }
    if (t.Previewing() == hit) t.StopPreview();
    else t.Preview(hit);
    if (t.CanSet() && hit != t.CurrentIdx())
        {
        if (t.Set(hit) == KErrNone)
            {
            TBuf<KMaxFileName + 16> m;
            m.Copy(_L("Alarm tone: "));
            TBuf<KMaxFileName> nm;
            t.Name(hit, nm);
            m.Append(nm.Left(m.MaxLength() - m.Length()));
            iView.Toast(m);
            }
        else iView.Toast(_L("Only the phone's Clock app can change the tone"));
        }
    iView.Redraw();
    }

} // namespace

CScreen* NewAlarmEditorL(CClockView& aView, TInt aAlarmId, TBool aNew)
    {
    Alarm* a = findAlarm(aView.S(), aAlarmId);
    if (!a) User::Leave(KErrNotFound);
    return new (ELeave) CAlarmEditor(aView, *a, aNew);
    }

CScreen* NewSoundPageL(CClockView& aView)
    {
    aView.Tones().Refresh();
    return new (ELeave) CSoundPage(aView);
    }
