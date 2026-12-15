// Pages pushed over the tabs: settings, a label editor, and the city search.
#include "screens.h"
#include "ui_gfx.h"
#include "app.hrh"
#include "../core/zones.h"

using namespace gl;

void Utf8(const char* aText, TDes& aOut)
    {
    UiUtf8(aText, aOut);
    }

namespace {

// ------------------------------------------------------------------ settings
enum { KSetSnooze = 0, KSetSilence, KSetBackup, KSetVibrate, KSetFormat, KSetRows };
static const TInt KSnoozeOpts[4] = { 5, 10, 15, 20 };
static const TInt KSilenceOpts[4] = { 5, 10, 15, 30 };

class CSettings : public CScreen
    {
public:
    CSettings(CClockView& aView) : CScreen(aView), iPress(-1) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Settings")); }
    TBool Page() const { return ETrue; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    void MenuChosen(TInt aId, TInt aOption);
private:
    TInt RowAt(const TPoint& aPt) const;
    TInt RowY(TInt aRow) const { return iArea.iTl.iY + iView.U(4) + aRow * iView.U(70); }
    void Row(TUiPainter& aP, TInt aRow, const TDesC& aTitle, const TDesC& aSub);
    TRect iArea;
    TInt iPress;
    };

static void Minutes(TInt aMin, TDes& aOut)
    {
    aOut.Zero();
    aOut.AppendNum(aMin);
    aOut.Append(_L(" minutes"));
    }

void CSettings::Row(TUiPainter& aP, TInt aRow, const TDesC& aTitle, const TDesC& aSub)
    {
    CClockView& v = iView;
    TInt y = RowY(aRow);
    TInt w = iArea.Width();
    if (iPress == aRow) aP.Rect(0, y, w, y + v.U(70), KUiCard);
    aP.Text(v.U(24), y + v.U(12), aTitle, KUiFg, v.U(17));
    aP.TextFit(v.U(24), y + v.U(38), aSub, KUiSub, v.U(14), w - v.U(116));
    }

void CSettings::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    ClockState& st = v.S();
    TInt w = aArea.Width();
    TBuf<24> t;
    Minutes(st.snoozeMin, t);
    Row(aP, KSetSnooze, _L("Snooze length"), t);
    aP.Icon(EIcDown, w - v.U(36), RowY(KSetSnooze) + v.U(35), v.U(16), KUiDim);
    Minutes(st.silenceMin, t);
    Row(aP, KSetSilence, _L("Silence after"), t);
    aP.Icon(EIcDown, w - v.U(36), RowY(KSetSilence) + v.U(35), v.U(16), KUiDim);
    Row(aP, KSetBackup, _L("Backup reminder"), _L("The phone's note a minute later"));
    v.DrawToggle(aP, w - v.U(76), RowY(KSetBackup) + v.U(19), st.backup);
    Row(aP, KSetVibrate, _L("Vibrate timers"), _L("When a timer rings"));
    v.DrawToggle(aP, w - v.U(76), RowY(KSetVibrate) + v.U(19), st.vibrate);
    Row(aP, KSetFormat, _L("Clock format"), st.h24 ? _L("24-hour, as set on the phone") : _L("12-hour, as set on the phone"));
    TInt y = RowY(KSetRows) + v.U(10);
    y += v.U(20) * aP.Wrap(_L("RetroClock rings its alarms itself, each with its own sound and volume. After the phone restarts, open RetroClock once; until then the backup reminder stands in."),
                          v.U(24), y, w - v.U(48), v.U(14), KUiSub, 5, EFalse, v.U(20), ETrue);
    y += v.U(16);
    if (!v.Clock().AlarmServiceOk())
        {
        y += v.U(20) * aP.Wrap(_L("The phone's alarm service could not be reached, so alarms can't be set right now."),
                              v.U(24), y, w - v.U(48), v.U(14), KUiErr, 3, EFalse, v.U(20), ETrue);
        y += v.U(16);
        }
    TBuf<40> about;
    about.Copy(_L("RetroClock "));
    TBuf<16> ver;
    Utf8(RC_VERSION, ver);
    about.Append(ver);
    aP.Text(v.U(24), y, about, KUiDim, v.U(14));
    }

TInt CSettings::RowAt(const TPoint& aPt) const
    {
    for (TInt r = 0; r < KSetFormat; r++)
        if (aPt.iY >= RowY(r) && aPt.iY < RowY(r) + iView.U(70)) return r;
    return -1;
    }

void CSettings::Touch(TInt aType, const TPoint& aPt, TInt64 /*aT*/)
    {
    TInt r = RowAt(aPt);
    if (aType != ETouchUp)
        {
        TInt p = aType == ETouchDown ? r : (r == iPress ? r : -1);
        if (p != iPress) { iPress = p; iView.Redraw(); }
        return;
        }
    TInt was = iPress;
    iPress = -1;
    iView.Redraw();
    if (r < 0 || r != was) return;
    ClockState& st = iView.S();
    switch (r)
        {
    case KSetSnooze:
    case KSetSilence:
        {
        const TInt* opts = r == KSetSnooze ? KSnoozeOpts : KSilenceOpts;
        TBuf<24> b[4];
        const TDesC* p[4];
        for (TInt i = 0; i < 4; i++) { Minutes(opts[i], b[i]); p[i] = &b[i]; }
        iView.Menu(this, r, p, 4, RowY(r) + iView.U(20));
        break;
        }
    case KSetBackup:
        st.backup = !st.backup;
        iView.Clock().CheckAlarms();        // adds or removes the backups
        for (TInt i = 0; i < st.timerCount; i++) iView.Clock().TimerEdited(st.timers[i]);
        iView.Clock().Save();
        break;
    case KSetVibrate:
        st.vibrate = !st.vibrate;
        iView.Clock().Save();
        break;
    default:
        break;
        }
    iView.Redraw();
    }

void CSettings::MenuChosen(TInt aId, TInt aOption)
    {
    if (aOption < 0 || aOption > 3) return;
    ClockState& st = iView.S();
    if (aId == KSetSnooze) st.snoozeMin = KSnoozeOpts[aOption];
    else st.silenceMin = KSilenceOpts[aOption];
    iView.Clock().Save();
    iView.Redraw();
    }

// ------------------------------------------------------------------ text field + keyboard
// shared by the label page and the city search
class TField
    {
public:
    void Draw(TUiPainter& aP, CClockView& v, const TRect& aBox, const TDesC& aText, const TDesC& aHint, TBool aFocus)
        {
        aP.RRect(aBox.iTl.iX, aBox.iTl.iY, aBox.iBr.iX, aBox.iBr.iY, aBox.Height() / 2, KUiCard2);
        TInt fs = v.U(17);
        TInt x = aBox.iTl.iX + v.U(20);
        TInt maxW = aBox.Width() - v.U(40);
        TInt ty = aBox.Center().iY - fs * 55 / 100;
        if (!aText.Length()) aP.TextFit(x, ty, aHint, KUiDim, fs, maxW);
        else
            {
            // keep the end in view
            TPtrC t(aText);
            while (t.Length() > 1 && aP.Width(t, fs) > maxW - v.U(4)) t.Set(t.Mid(1));
            aP.Text(x, ty, t, KUiFg, fs);
            x += aP.Width(t, fs);
            }
        if (aFocus) aP.Rect(x + v.U(1), aBox.Center().iY - fs * 6 / 10, x + v.U(3), aBox.Center().iY + fs * 6 / 10, KUiAcc);
        }
    };

static void Edit(TDes& aText, TInt aKey)
    {
    if (aKey == 8) { if (aText.Length()) aText.SetLength(aText.Length() - 1); }
    else if (aKey >= 32 && aText.Length() < aText.MaxLength()) aText.Append(TChar(aKey));
    }

class CTextPage : public CScreen
    {
public:
    CTextPage(CClockView& aView, MTextOwner& aOwner, TInt aId, const TDesC& aTitle, const TDesC& aText)
        : CScreen(aView), iOwner(aOwner), iId(aId)
        {
        iTitle.Copy(aTitle.Left(iTitle.MaxLength()));
        iText.Copy(aText.Left(iText.MaxLength()));
        }
    void Title(TDes& aOut) const { aOut.Copy(iTitle); }
    TBool Page() const { return ETrue; }
    void Draw(TUiPainter& aP, const TRect& aArea)
        {
        iArea = aArea;
        TRect f(iView.U(16), aArea.iTl.iY + iView.U(12), aArea.Width() - iView.U(16), aArea.iTl.iY + iView.U(64));
        iField.Draw(aP, iView, f, iText, _L("Label"), ETrue);
        iKbd.Draw(aP, KbdBox());
        }
    void Touch(TInt aType, const TPoint& aPt, TInt64 /*aT*/)
        {
        TInt k = iKbd.Touch(aType, aPt, KbdBox());
        iView.Redraw();
        if (aType != ETouchUp || !k) return;
        if (k == 13)
            {
            iText.TrimAll();
            iOwner.TextEntered(iId, iText);
            iView.Pop();            // deletes this page: nothing after this
            return;
            }
        Edit(iText, k);
        }
private:
    TRect KbdBox() const
        {
        TInt h = iKbd.Height(iArea.Width());
        return TRect(0, iArea.iBr.iY - h, iArea.Width(), iArea.iBr.iY);
        }
    MTextOwner& iOwner;
    TInt iId;
    TBuf<32> iTitle;
    TBuf<40> iText;
    TRect iArea;
    TField iField;
    TClockKeyboard iKbd;
    };

// ------------------------------------------------------------------ city search
class CCitySearch : public CScreen
    {
public:
    CCitySearch(CClockView& aView) : CScreen(aView), iKbdOn(ETrue), iPress(-1) { Search(); }
    void Title(TDes& aOut) const { aOut.Copy(_L("Add a city")); }
    TBool Page() const { return ETrue; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    TBool Animate(TInt64 aNow) { return iScroll.Step(aNow); }
private:
    void Search();
    TRect FieldBox() const { return TRect(iView.U(16), iArea.iTl.iY + iView.U(8), iArea.Width() - iView.U(16), iArea.iTl.iY + iView.U(60)); }
    TRect KbdBox() const
        {
        TInt h = iKbdOn ? iKbd.Height(iArea.Width()) : 0;
        return TRect(0, iArea.iBr.iY - h, iArea.Width(), iArea.iBr.iY);
        }
    TRect ListBox() const { return TRect(0, FieldBox().iBr.iY + iView.U(8), iArea.Width(), KbdBox().iTl.iY); }
    TInt RowH() const { return iView.U(58); }
    TBuf<32> iQuery;
    TInt iFound[300];
    TInt iCount;
    TBool iKbdOn;
    TClockKeyboard iKbd;
    TField iField;
    TScroller iScroll;
    TRect iArea;
    TInt iTarget;           // 0 list, 1 keyboard, 2 field
    TPoint iDownPt;
    TBool iDrag;
    TInt iPress;
    };

void CCitySearch::Search()
    {
    char q[100];
    UiToUtf8(iQuery, q, sizeof(q));
    iCount = searchCities(q, iFound, 300);
    iScroll.SetPos(0);
    }

void CCitySearch::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    TRect lb = ListBox();
    iScroll.SetMax(iCount * RowH() - lb.Height());
    aP.SetClip(lb);
    TInt y = lb.iTl.iY - iScroll.Pos();
    ClockState& s = v.S();
    TInt first = Max(0, iScroll.Pos() / RowH());
    y += first * RowH();
    for (TInt i = first; i < iCount && y < lb.iBr.iY; i++, y += RowH())
        {
        const City& c = city(iFound[i]);
        if (i == iPress) aP.Rect(0, y, aArea.Width(), y + RowH(), KUiCard);
        TBuf<48> name, region;
        Utf8(c.name, name);
        Utf8(c.region, region);
        TBool added = EFalse;
        for (TInt k = 0; k < s.cityCount; k++) if (s.cities[k] == iFound[i]) added = ETrue;
        aP.TextFit(v.U(24), y + v.U(9), name, KUiFg, v.U(17), aArea.Width() - v.U(80));
        aP.TextFit(v.U(24), y + v.U(33), region, KUiSub, v.U(14), aArea.Width() - v.U(80));
        if (added) aP.Icon(EIcCheck, aArea.Width() - v.U(36), y + RowH() / 2, v.U(18), KUiAcc);
        }
    if (!iCount) aP.TextCentre(aArea.Width() / 2, lb.iTl.iY + v.U(24), _L("No matching cities"), KUiDim, v.U(15));
    aP.NoClip();
    iField.Draw(aP, v, FieldBox(), iQuery, _L("Search for a city"), iKbdOn);
    aP.Icon(EIcSearch, FieldBox().iBr.iX - v.U(28), FieldBox().Center().iY, v.U(18), KUiSub);
    if (iKbdOn) iKbd.Draw(aP, KbdBox());
    }

void CCitySearch::Touch(TInt aType, const TPoint& aPt, TInt64 aT)
    {
    if (aType == ETouchDown)
        {
        iDownPt = aPt;
        iDrag = EFalse;
        if (iKbdOn && KbdBox().Contains(aPt)) iTarget = 1;
        else if (FieldBox().Contains(aPt)) iTarget = 2;
        else
            {
            iTarget = 0;
            iScroll.Down(aT, aPt.iY);
            TRect lb = ListBox();
            TInt i = (aPt.iY - lb.iTl.iY + iScroll.Pos()) / RowH();
            iPress = lb.Contains(aPt) && i < iCount ? i : -1;
            }
        }
    if (iTarget == 1)
        {
        TInt k = iKbd.Touch(aType, aPt, KbdBox());
        if (aType == ETouchUp && k)
            {
            if (k == 13) iKbdOn = EFalse;
            else { Edit(iQuery, k); Search(); }
            }
        }
    else if (iTarget == 2)
        {
        if (aType == ETouchUp) iKbdOn = ETrue;
        }
    else if (aType == ETouchMove)
        {
        if (!iDrag && Abs(aPt.iY - iDownPt.iY) > iView.U(10)) { iDrag = ETrue; iPress = -1; }
        if (iDrag) iScroll.Drag(aT, aPt.iY);
        }
    else if (aType == ETouchUp)
        {
        if (iDrag) iScroll.Up(aT, aPt.iY);
        else if (iPress >= 0)
            {
            TInt ci = iFound[iPress];
            iPress = -1;
            ClockState& s = iView.S();
            TBool had = EFalse;
            for (TInt k = 0; k < s.cityCount; k++) if (s.cities[k] == ci) had = ETrue;
            if (!had && !addCity(s, ci)) { iView.Toast(_L("No room for more cities")); iView.Redraw(); return; }
            iView.Clock().Save();
            iView.Pop();            // deletes this page: nothing after this
            return;
            }
        iPress = -1;
        }
    iView.Redraw();
    }

} // namespace

CScreen* NewSettingsL(CClockView& aView)
    {
    return new (ELeave) CSettings(aView);
    }

CScreen* NewTextPageL(CClockView& aView, MTextOwner& aOwner, TInt aId, const TDesC& aTitle, const TDesC& aText)
    {
    return new (ELeave) CTextPage(aView, aOwner, aId, aTitle, aText);
    }

CScreen* NewCitySearchL(CClockView& aView)
    {
    return new (ELeave) CCitySearch(aView);
    }
