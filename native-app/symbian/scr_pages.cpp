// Pages pushed over the tabs: settings, a label editor, and the city search.
#include "screens.h"
#include "ui_gfx.h"
#include "app.hrh"
#include "tones.h"
#include "../core/zones.h"

using namespace gl;

void Utf8(const char* aText, TDes& aOut)
    {
    UiUtf8(aText, aOut);
    }

namespace {

// ------------------------------------------------------------------ settings
class CSettings : public CScreen
    {
public:
    CSettings(CClockView& aView) : CScreen(aView), iPressSound(EFalse) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("Settings")); }
    TBool Page() const { return ETrue; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
private:
    TRect iArea;
    TBool iPressSound;
    };

void CSettings::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt y = aArea.iTl.iY + v.U(8);
    aP.Text(v.U(24), y + v.U(12), _L("Vibrate timers"), KUiFg, v.U(17));
    aP.Text(v.U(24), y + v.U(38), _L("When a timer rings"), KUiSub, v.U(14));
    v.DrawToggle(aP, w - v.U(76), y + v.U(16), v.S().vibrate);
    y += v.U(76);
    aP.Text(v.U(24), y + v.U(12), _L("Clock format"), KUiFg, v.U(17));
    aP.Text(v.U(24), y + v.U(38), v.S().h24 ? _L("24-hour, as set on the phone") : _L("12-hour, as set on the phone"), KUiSub, v.U(14));
    y += v.U(76);
    // the phone's alarm tone (opens the alarm sound page)
    if (iPressSound) aP.Rect(0, y, w, y + v.U(72), KUiCard);
    aP.Text(v.U(24), y + v.U(12), _L("Alarm sound"), KUiFg, v.U(17));
    TBuf<KMaxFileName> tone;
    v.Tones().CurrentName(tone);
    aP.TextFit(v.U(24), y + v.U(38), tone, KUiSub, v.U(14), w - v.U(80));
    aP.Icon(EIcChevron, w - v.U(32), y + v.U(36), v.U(16), KUiDim);
    y += v.U(76);
    y += v.U(20) * aP.Wrap(_L("Alarms ring through the phone's own alarms, even in the Silent profile. Snooze length and volume are set in the phone's Clock app."),
                          v.U(24), y, w - v.U(48), v.U(14), KUiSub, 4, EFalse, v.U(20), ETrue);
    y += v.U(24);
    if (!v.Clock().AlarmServiceOk())
        {
        y += v.U(20) * aP.Wrap(_L("The phone's alarm service could not be reached, so alarms can't be set right now."),
                              v.U(24), y, w - v.U(48), v.U(14), KUiErr, 3, EFalse, v.U(20), ETrue);
        y += v.U(24);
        }
    TBuf<40> about;
    about.Copy(_L("RetroClock "));
    TBuf<16> ver;
    Utf8(RC_VERSION, ver);
    about.Append(ver);
    aP.Text(v.U(24), y, about, KUiDim, v.U(14));
    }

void CSettings::Touch(TInt aType, const TPoint& aPt, TInt64 /*aT*/)
    {
    TInt y = iArea.iTl.iY + iView.U(8);
    TInt sy = y + 2 * iView.U(76);
    TBool onSound = aPt.iY >= sy && aPt.iY < sy + iView.U(72);
    if (aType != ETouchUp)
        {
        TBool p = aType == ETouchDown ? onSound : (iPressSound && onSound);
        if (p != iPressSound) { iPressSound = p; iView.Redraw(); }
        return;
        }
    if (iPressSound && onSound)
        {
        iPressSound = EFalse;
        CScreen* page = NULL;
        TRAPD(err, page = NewSoundPageL(iView));
        if (err == KErrNone) iView.Push(page);
        return;
        }
    iPressSound = EFalse;
    if (aPt.iY >= y && aPt.iY < y + iView.U(72))
        {
        iView.S().vibrate = !iView.S().vibrate;
        iView.Clock().Save();
        iView.Redraw();
        }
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
