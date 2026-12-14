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
    TInt HeadH() const { return iView.U(170); }
    TInt RowH() const { return iView.U(84); }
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
    // the time here
    TInt x = v.U(24);
    v.DrawTime(aP, x, aTop + v.U(20), c.h, c.mi, v.U(72), kVfThin, KUiFg, v.U(26));
    char b[64];
    Text t(b, sizeof(b));
    fmtDate(c, t);
    TBuf<64> line;
    Utf8(b, line);
    aP.Text(x, aTop + v.U(108), line, KUiSub, v.U(16));
    i64 next = nextAlarm(s, local, NULL);
    if (next)
        {
        t.clear();
        fmtNextAlarm(next, s.h24, t);
        Utf8(b, line);
        aP.Icon(EIcAlarm, x + v.U(9), aTop + v.U(146), v.U(16), KUiSub);
        aP.Text(x + v.U(24), aTop + v.U(136), line, KUiSub, v.U(15));
        }
    TInt y = aTop + HeadH();
    aP.Rect(v.U(16), y - v.U(8), aW - v.U(16), y - v.U(7), KUiLine);
    if (!s.cityCount)
        {
        aP.TextCentre(aW / 2, y + v.U(30), _L("No locations"), KUiDim, v.U(16));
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
        TInt tw = v.TimeWidth(aP, cc.h, cc.mi, v.U(34), v.U(16));
        aP.TextFit(v.U(24), y + v.U(16), name, KUiFg, v.U(19), aW - v.U(48) - tw - v.U(12));
        t.clear();
        fmtOffset(diff, day, t);
        Utf8(b, line);
        aP.TextFit(v.U(24), y + v.U(46), line, KUiSub, v.U(14), aW - v.U(48) - tw - v.U(12));
        v.DrawTime(aP, aW - v.U(24) - tw, y + v.U(24), cc.h, cc.mi, v.U(34), kVfLight, KUiFg, v.U(16));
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
