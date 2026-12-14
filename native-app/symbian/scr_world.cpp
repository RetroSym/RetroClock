// World clock tab: the time here (big), today's date and the next alarm, then the
// chosen cities with how far ahead or behind they are. + opens the city search.
#include "screens.h"
#include "../core/ctime.h"
#include "../core/zones.h"

using namespace gl;

namespace {

class CWorld : public CListScreen
    {
public:
    CWorld(CClockView& aView) : CListScreen(aView), iMenuCity(-1) {}
    void Title(TDes& aOut) const { aOut.Copy(_L("World clock")); }
    TBool Fab() const { return ETrue; }
    void FabPressed() { iView.Push(NewCitySearchL(iView)); }
    void MenuChosen(TInt aId, TInt aOption);
protected:
    TInt ContentHeight(TInt aW);
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea);
    void Tap(const TPoint& aPt);
private:
    TInt HeadH() const { return iView.U(158); }
    TInt RowH() const { return iView.U(80); }
    TInt iMenuCity;
    };

TInt CWorld::ContentHeight(TInt /*aW*/)
    {
    return HeadH() + Max(1, iView.S().cityCount) * RowH() + iView.U(100);
    }

void CWorld::DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& /*aArea*/)
    {
    CClockView& v = iView;
    ClockState& s = v.S();
    TInt64 local = v.Clock().NowLocal();
    TInt64 utc = v.Clock().NowUtcMs() / 1000;
    Civil c;
    civilFromSecs(local, c);
    // the time here, centred, then the date on the left and the next alarm on the right
    TInt th = v.U(64), ap = v.U(24);
    TInt tw0 = v.TimeWidth(aP, c.h, c.mi, th, ap);
    v.DrawTime(aP, (aW - tw0) / 2, aTop + v.U(22), c.h, c.mi, th, kVfRegular, KUiFg, ap);
    TInt x = v.U(20);
    TInt ry = aTop + v.U(112);
    char b[64];
    Text t(b, sizeof(b));
    fmtDate(c, t);
    TBuf<64> line;
    Utf8(b, line);
    aP.Text(x, ry, line, KUiFg, v.U(15));
    i64 next = nextAlarm(s, local, NULL);
    if (next)
        {
        t.clear();
        fmtNextAlarm(next, s.h24, t);
        Utf8(b, line);
        TInt lw = aP.Width(line, v.U(15));
        aP.Text(aW - x - lw, ry, line, KUiFg, v.U(15));
        aP.Icon(EIcAlarm, aW - x - lw - v.U(14), ry + v.U(9), v.U(17), KUiFg);
        }
    TInt y = aTop + HeadH();
    aP.Rect(v.U(20), y - v.U(10), aW - v.U(20), y - v.U(9), KUiLine);
    if (!s.cityCount)
        {
        aP.TextCentre(aW / 2, y + v.U(90), _L("No locations"), KUiFg, v.U(22));
        return;
        }
    TInt64 localDay = floorDiv(local, 86400);
    for (TInt i = 0; i < s.cityCount; i++)
        {
        TInt ci = s.cities[i];
        TInt64 wall = cityTime(ci, utc);
        TInt diff = (TInt)((wall - local) / 60);
        TInt day = (TInt)(floorDiv(wall, 86400) - localDay);
        if (iPressY >= y && iPressY < y + RowH()) aP.Rect(0, y, aW, y + RowH(), KUiCard);
        const City& ct = city(ci);
        TBuf<48> name;
        Utf8(ct.name, name);
        Civil cc;
        civilFromSecs(wall, cc);
        TInt tw = v.TimeWidth(aP, cc.h, cc.mi, v.U(32), v.U(15));
        TInt nw = aW - v.U(40) - tw - v.U(12);
        aP.TextFit(v.U(20), y + v.U(16), name, KUiFg, v.U(18), nw);
        t.clear();
        fmtOffset(diff, day, t);
        Utf8(b, line);
        // the offset may take two lines rather than being cut short
        aP.Wrap(line, v.U(20), y + v.U(42), nw, v.U(13), KUiSub, 2, EFalse, 0, ETrue);
        v.DrawTime(aP, aW - v.U(20) - tw, y + (RowH() - v.U(32)) / 2, cc.h, cc.mi, v.U(32), kVfLight, KUiFg, v.U(15));
        y += RowH();
        }
    }

void CWorld::Tap(const TPoint& aPt)
    {
    TInt i = (aPt.iY - HeadH()) / RowH();
    if (aPt.iY < HeadH() || i >= iView.S().cityCount) return;
    iMenuCity = iView.S().cities[i];
    _LIT(KRemove, "Remove");
    const TDesC* opts[1] = { &KRemove };
    TInt y = iArea.iTl.iY - ScrollPos() + HeadH() + i * RowH() + RowH() / 2;
    iView.Menu(this, 0, opts, 1, y);
    }

void CWorld::MenuChosen(TInt /*aId*/, TInt aOption)
    {
    if (aOption == 0 && iMenuCity >= 0)
        {
        removeCity(iView.S(), iMenuCity);
        iView.Clock().Save();
        }
    iMenuCity = -1;
    iView.Redraw();
    }

} // namespace

CScreen* NewWorldL(CClockView& aView)
    {
    return new (ELeave) CWorld(aView);
    }
