// clockview: see clockview.h
#include <e32math.h>
#include <e32keys.h>
#include <coemain.h>
#include <eikenv.h>
#include <eikappui.h>
#include <apgtask.h>
#include <aknappui.h>   // AknDef.h: KEikDynamicLayoutVariantSwitch
#include <aknkeylock.h>
#include "clockview.h"
#include "bmputil.h"
#include "screens.h"
#include "tones.h"
#include "ringer.h"
#include "ui_log.h"
#include "../core/ctime.h"
#include "../core/vfont.h"

using namespace gl;

// ------------------------------------------------------------------ list screens
void CListScreen::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    iScroll.SetMax(ContentHeight(aArea.Width()) - aArea.Height());
    aP.SetClip(aArea);
    DrawList(aP, aArea.Width(), aArea.iTl.iY - iScroll.Pos(), aArea);
    aP.NoClip();
    }

void CListScreen::ScrollTo(TInt aY)
    {
    iScroll.AnimateTo(aY, iView.Now());
    iView.Redraw();
    }

void CListScreen::Touch(TInt aType, const TPoint& aPt, TInt64 aT)
    {
    TPoint c(aPt.iX, aPt.iY - iArea.iTl.iY + iScroll.Pos());
    switch (aType)
        {
    case ETouchDown:
        iScroll.Down(aT, aPt.iY);
        iDownPt = aPt;
        iDragging = EFalse;
        iPressY = c.iY;
        iPressPt = c;
        Pressed(c);
        break;
    case ETouchMove:
        if (!iDragging && Abs(aPt.iY - iDownPt.iY) > iView.U(10)) { iDragging = ETrue; iPressY = -1; }
        if (iDragging) iScroll.Drag(aT, aPt.iY);
        break;
    case ETouchUp:
        if (iDragging) iScroll.Up(aT, aPt.iY);
        iPressY = -1;
        if (!iDragging) Tap(c);
        break;
        }
    iView.Redraw();
    }

TBool CListScreen::Animate(TInt64 aNow)
    {
    return iScroll.Step(aNow);
    }

// ------------------------------------------------------------------ keyboard
static const char* const KRows[2][3] =
    {
    { "qwertyuiop", "asdfghjkl", "zxcvbnm" },
    { "1234567890", "-/:;()&@'", ".,?!#+=" }
    };

TInt TClockKeyboard::KeyAt(const TPoint& aPt, const TRect& aBox, TRect& aKey) const
    {
    if (!aBox.Contains(aPt)) return 0;
    TInt rowH = aBox.Height() / 4;
    TInt kw = aBox.Width() / 10;
    TInt row = (aPt.iY - aBox.iTl.iY) / rowH;
    if (row > 3) row = 3;
    TInt y = aBox.iTl.iY + row * rowH;
    if (row < 3)
        {
        const char* keys = KRows[iNum ? 1 : 0][row];
        TInt n = User::StringLength((const TUint8*)keys);
        TInt x0 = aBox.iTl.iX + (aBox.Width() - n * kw) / 2;
        if (row == 2)
            {
            // shift / layout key on the left, backspace on the right
            TInt side = (aBox.Width() - n * kw) / 2;
            if (aPt.iX < aBox.iTl.iX + side) { aKey.SetRect(aBox.iTl.iX, y, aBox.iTl.iX + side, y + rowH); return 1; }
            if (aPt.iX >= aBox.iBr.iX - side) { aKey.SetRect(aBox.iBr.iX - side, y, aBox.iBr.iX, y + rowH); return 8; }
            }
        TInt i = (aPt.iX - x0) / kw;
        if (aPt.iX < x0 || i >= n) return 0;
        aKey.SetRect(x0 + i * kw, y, x0 + (i + 1) * kw, y + rowH);
        TInt c = keys[i];
        if (!iNum && iShift && c >= 'a' && c <= 'z') c -= 32;
        return c;
        }
    // bottom row: 123 | space | done
    TInt a = aBox.iTl.iX + kw * 2, b = aBox.iBr.iX - kw * 2;
    if (aPt.iX < a) { aKey.SetRect(aBox.iTl.iX, y, a, y + rowH); return 2; }
    if (aPt.iX >= b) { aKey.SetRect(b, y, aBox.iBr.iX, y + rowH); return 13; }
    aKey.SetRect(a, y, b, y + rowH);
    return ' ';
    }

void TClockKeyboard::Draw(TUiPainter& aP, const TRect& aBox)
    {
    aP.Rect(aBox.iTl.iX, aBox.iTl.iY, aBox.iBr.iX, aBox.iBr.iY, KUiBar);
    TInt rowH = aBox.Height() / 4;
    TInt kw = aBox.Width() / 10;
    TInt g = Max(2, kw / 12);
    TInt fs = rowH * 42 / 100;
    for (TInt row = 0; row < 4; row++)
        {
        TInt y = aBox.iTl.iY + row * rowH;
        if (row < 3)
            {
            const char* keys = KRows[iNum ? 1 : 0][row];
            TInt n = User::StringLength((const TUint8*)keys);
            TInt x0 = aBox.iTl.iX + (aBox.Width() - n * kw) / 2;
            for (TInt i = 0; i < n; i++)
                {
                TInt c = keys[i];
                if (!iNum && iShift && c >= 'a' && c <= 'z') c -= 32;
                TBool down = iPressed == c;
                aP.RRect(x0 + i * kw + g, y + g, x0 + (i + 1) * kw - g, y + rowH - g, g * 3, down ? KUiLine : KUiCard2);
                TBuf<1> t;
                t.Append(TChar(c));
                aP.TextCentre(x0 + i * kw + kw / 2, y + (rowH - fs) / 2 - fs / 10, t, KUiFg, fs);
                }
            if (row == 2)
                {
                TInt side = (aBox.Width() - n * kw) / 2;
                aP.RRect(aBox.iTl.iX + g, y + g, aBox.iTl.iX + side - g, y + rowH - g, g * 3, (iShift && !iNum) ? KUiAcc : KUiLine);
                if (iNum) aP.TextCentre(aBox.iTl.iX + side / 2, y + (rowH - fs) / 2, _L("#"), KUiFg, fs);
                else aP.Icon(EIcUp, aBox.iTl.iX + side / 2, y + rowH / 2, fs, iShift ? KUiOnAcc : KUiFg);
                aP.RRect(aBox.iBr.iX - side + g, y + g, aBox.iBr.iX - g, y + rowH - g, g * 3, iPressed == 8 ? KUiCard2 : KUiLine);
                aP.Icon(EIcBackspace, aBox.iBr.iX - side / 2, y + rowH / 2, fs + fs / 3, KUiFg);
                }
            }
        else
            {
            TInt a = aBox.iTl.iX + kw * 2, b = aBox.iBr.iX - kw * 2;
            aP.RRect(aBox.iTl.iX + g, y + g, a - g, y + rowH - g, g * 3, KUiLine);
            aP.TextCentre((aBox.iTl.iX + a) / 2, y + (rowH - fs) / 2, iNum ? _L("abc") : _L("123"), KUiFg, fs * 85 / 100);
            aP.RRect(a + g, y + g, b - g, y + rowH - g, g * 3, iPressed == ' ' ? KUiLine : KUiCard2);
            aP.RRect(b + g, y + g, aBox.iBr.iX - g, y + rowH - g, g * 3, KUiAcc);
            aP.Icon(EIcCheck, (b + aBox.iBr.iX) / 2, y + rowH / 2, fs + fs / 3, KUiOnAcc);
            }
        }
    }

TInt TClockKeyboard::Touch(TInt aType, const TPoint& aPt, const TRect& aBox)
    {
    TRect k;
    TInt key = KeyAt(aPt, aBox, k);
    if (aType == ETouchDown || aType == ETouchMove) { iPressed = key; return 0; }
    iPressed = -1;
    if (key == 1) { if (iNum) iNum = EFalse; else iShift = !iShift; return 0; }
    if (key == 2) { iNum = !iNum; return 0; }
    if (key > 2 && key != 8 && key != 13 && iShift && !iNum) iShift = EFalse;
    return key;
    }

// ------------------------------------------------------------------ view
CClockView* CClockView::NewL(RFs& aFs)
    {
    CClockView* self = new (ELeave) CClockView;
    CleanupStack::PushL(self);
    self->ConstructL(aFs);
    CleanupStack::Pop(self);
    return self;
    }

CClockView::CClockView() : iFg(ETrue), iPressedTab(-1)
    {
    }

void CClockView::ConstructL(RFs& aFs)
    {
    CreateWindowL();
    SetExtentToWholeScreen();
    iSize = Rect().Size();
    EnableDragEvents();
    iClock = CClock::NewL(aFs, *this);
    iTones = CTones::NewL(aFs);
    TRAPD(volErr, iVol = CVolKeys::NewL(*this));
    if (volErr != KErrNone) UiLog(_L("view: volume keys %d"), volErr);
    CreateBuffersL();
    iFrames = CFrameTimer::NewL(*this, 16667);
    iTick = CPeriodic::NewL(CActive::EPriorityStandard);
    iRoots[ETabAlarms] = NewAlarmsL(*this);
    iRoots[ETabWorld] = NewWorldL(*this);
    iRoots[ETabTimers] = NewTimersL(*this);
    iRoots[ETabStopwatch] = NewStopwatchL(*this);
    iRoots[ETabBedtime] = NewBedtimeL(*this);
    iTab = S().tab;
    if (iTab < 0 || iTab >= ETabCount) iTab = 0;
    iRoots[iTab]->Activated();
    ActivateL();
    ScheduleTick();
    Redraw();
    }

CClockView::~CClockView()
    {
    delete iTick;
    delete iFrames;
    iPages.ResetAndDestroy();
    for (TInt i = 0; i < ETabCount; i++) delete iRoots[i];
    delete iFonts;
    delete iFontCanvas;
    delete iBack;
    delete iVol;
    delete iTones;
    delete iClock;
    }

void CClockView::CreateBuffersL()
    {
    delete iFonts; iFonts = NULL;
    delete iFontCanvas; iFontCanvas = NULL;
    delete iBack; iBack = NULL;
    iBack = CUiCanvas::NewL(iSize, EColor16MU, ETrue);
    iFontCanvas = CUiCanvas::NewL(TSize(8, 8), EColor16MU);
    iFonts = CUiFonts::NewL(iBack->Device());
    }

void CClockView::SizeChanged()
    {
    TSize s = Rect().Size();
    if (s == iSize || s.iWidth <= 0) return;
    iSize = s;
    TRAPD(err, CreateBuffersL());
    if (err != KErrNone) UiLog(_L("view: buffers %d"), err);
    Redraw();
    }

void CClockView::HandleResourceChange(TInt aType)
    {
    CCoeControl::HandleResourceChange(aType);
    if (aType == KEikDynamicLayoutVariantSwitch) SetExtentToWholeScreen();
    }

TInt64 CClockView::Now() const { return UiNowUs(); }

TInt CClockView::FirstWeekday() const
    {
    TLocale loc;
    TInt d = loc.StartOfWeek();         // TDay: EMonday 0 .. ESunday 6
    return (d >= 0 && d <= 6) ? d : 0;
    }

CScreen* CClockView::Active()
    {
    if (iPages.Count()) return iPages[iPages.Count() - 1];
    return iRoots[iTab];
    }

void CClockView::Redraw()
    {
    iDirty = ETrue;
    StartFrames();
    }

void CClockView::StartFrames()
    {
    if (iFg && iFrames && !iFrames->Running()) iFrames->Start();
    }

void CClockView::SetForeground(TBool aFg)
    {
    iFg = aFg;
    if (!aFg)
        {
        iFrames->Stop();
        iTick->Cancel();
        UpdateVolumeKeys();
        return;
        }
    UpdateVolumeKeys();
    iClock->LocaleChanged();
    ScheduleTick();
    Redraw();
    }

// once a second, just after the second changes, so clocks turn over on time
void CClockView::ScheduleTick()
    {
    iTick->Cancel();
    if (!iFg) return;
    TInt64 ms = iClock->NowUtcMs();
    TInt wait = (TInt)(1000 - ms % 1000) * 1000 + 5000;
    iTick->Start(wait, 1000000, TCallBack(TickCb, this));
    }

TInt CClockView::TickCb(TAny* aSelf)
    {
    CClockView* v = static_cast<CClockView*>(aSelf);
    if (v->iToastUntil && v->Now() > v->iToastUntil) v->iToastUntil = 0;
    // a timer took the keylock off to ring: it goes back on once nothing rings
    if (v->iUnlocked && !v->iClock->RingingAlarm() && !v->iClock->Ringing()) v->KeyLock(EFalse);
    v->UpdateVolumeKeys();
    v->Redraw();
    return 0;
    }

void CClockView::Frame()
    {
    TInt64 now = Now();
    TBool more = EFalse;
    CScreen* s = Active();
    if (s->Animate(now)) more = ETrue;
    if (s->Live()) more = ETrue;
    if (iTabAnim.On()) { iTabAnim.Value(now); more = ETrue; }
    if (iToastUntil && now > iToastUntil) { iToastUntil = 0; iDirty = ETrue; }
    if (more || iDirty)
        {
        iDirty = EFalse;
        Render();
        DrawNow();
        }
    if (!more) iFrames->Stop();
    }

// a sound opening or just closed: about 6 frames a second, so the phone's sound system, which
// runs below the app in front, gets the CPU (at 60 frames a second the open hung)
TInt CClockView::MinGapUs()
    {
    return RingerBusy() ? 150000 : 0;
    }

void CClockView::Draw(const TRect& /*aRect*/) const
    {
    CWindowGc& gc = SystemGc();
    if (iBack) gc.BitBlt(TPoint(0, 0), iBack->Bitmap());
    }

// ------------------------------------------------------------------ layout
static TInt TopH(const CClockView& v) { return v.U(56); }
static TInt TabH(const CClockView& v) { return v.U(72); }

static TRect FabRect(const CClockView& v)
    {
    // bottom right, as on the phone's own clock app
    TInt s = v.U(60);
    TInt y2 = v.H() - TabH(v) - v.U(16);
    TInt x2 = v.W() - v.U(16);
    return TRect(x2 - s, y2 - s, x2, y2);
    }

void CClockView::Render()
    {
    HB_STAGE("render");
    CFbsBitGc& gc = iBack->Gc();
    TUiPainter p(gc, *iFonts, W());
    p.SetTarget(iBack->Bitmap());
    p.SetOrigin(TPoint(0, 0));
    p.NoClip();
    p.Rect(0, 0, W(), H(), KUiBg);
    CScreen* s = Active();
    if (s->FullScreen())
        {
        s->Draw(p, TRect(0, 0, W(), H()));
        p.NoClip();
        RenderToast(p);
        gHbFrames++;
        return;
        }
    TRect area(0, TopH(*this), W(), s->Page() ? H() : H() - TabH(*this));
    s->Draw(p, area);
    p.NoClip();
    RenderTopBar(p, s);
    if (!s->Page())
        {
        RenderTabs(p);
        if (s->Fab()) RenderFab(p);
        }
    RenderToast(p);
    if (iMenuOn) RenderMenu(p);
    if (iPickOn) RenderPicker(p);
    gHbFrames++;
    }

void CClockView::RenderTopBar(TUiPainter& aP, CScreen* aS)
    {
    TInt h = TopH(*this);
    aP.Rect(0, 0, W(), h, KUiBg);
    TBuf<48> title;
    aS->Title(title);
    TInt x = U(20);
    TInt right = W() - U(16);
    if (aS->Page())
        {
        aP.Icon(EIcBack, U(30), h / 2, U(22), KUiFg);
        x = U(60);
        }
    else
        {
        if (iTarget == EMenuBtn) aP.Circle(W() - U(30), h / 2, U(20), KUiCard2);
        aP.Icon(EIcMore, W() - U(30), h / 2, U(22), KUiFg);
        right = W() - U(58);
        }
    // the phone's own status bar is hidden in here, so the time sits small at the top right
    TBuf<16> now;
    NowText(now);
    TInt fs = U(15);
    TInt tw = aP.Width(now, fs);
    aP.TextRight(right, h / 2 - fs / 2 - U(1), now, KUiSub, fs);
    aP.TextFit(x, h / 2 - U(12), title, KUiFg, U(21), right - tw - U(12) - x);
    }

// the time now, as the top bar shows it: 7:05 or 19:05, as the phone is set
void CClockView::NowText(TDes& aOut)
    {
    Civil c;
    civilFromSecs(iClock->NowLocal(), c);
    char b[16];
    Text t(b, sizeof(b));
    fmtClockLine(c.h, c.mi, S().h24, t);
    Utf8(b, aOut);
    }

static const TInt KTabIcons[ETabCount] = { EIcAlarm, EIcGlobe, EIcHourglass, EIcStopwatch, EIcBed };

void CClockView::RenderTabs(TUiPainter& aP)
    {
    TInt y = H() - TabH(*this);
    aP.Rect(0, y, W(), H(), KUiBar);
    _LIT(KT0, "Alarms"); _LIT(KT1, "World clock"); _LIT(KT2, "Timers"); _LIT(KT3, "Stopwatch"); _LIT(KT4, "Bedtime");
    const TDesC* names[ETabCount] = { &KT0, &KT1, &KT2, &KT3, &KT4 };
    TInt tw = W() / ETabCount;
    TInt grow = iTabAnim.On() ? iTabAnim.Value(Now()) : 1000;
    for (TInt i = 0; i < ETabCount; i++)
        {
        TInt cx = i * tw + tw / 2;
        TInt iy = y + U(25);
        TBool on = i == iTab;
        // the pill sits behind the icon only (56 x 30), so neighbours never touch
        if (on)
            {
            TInt pw = U(14) + (U(14) * grow) / 1000;
            aP.RRect(cx - pw, iy - U(15), cx + pw, iy + U(15), U(15), KUiPill);
            }
        else if (i == iPressedTab)
            aP.RRect(cx - U(28), iy - U(15), cx + U(28), iy + U(15), U(15), KUiCard2);
        aP.Icon(KTabIcons[i], cx, iy, U(21), on ? KUiFg : KUiSub);
        // a ringing timer: dot on its tab
        if (i == ETabTimers && iClock->Ringing()) aP.Circle(cx + U(14), iy - U(11), U(4), KUiErr);
        aP.TextCentre(cx, y + U(46), *names[i], on ? KUiFg : KUiSub, U(12), on);
        }
    }

void CClockView::RenderFab(TUiPainter& aP)
    {
    TRect r = FabRect(*this);
    aP.RRect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, U(17), iFabDown ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc);
    aP.Icon(EIcPlus, r.Center().iX, r.Center().iY, U(24), KUiOnAcc);
    }

void CClockView::RenderToast(TUiPainter& aP)
    {
    if (!iToastUntil) return;
    TInt fs = U(15);
    TInt maxW = W() - U(48);
    TInt lines = aP.Wrap(iToast, 0, 0, maxW - U(32), fs, 0, 3, EFalse, 0, EFalse);
    TInt tw = lines > 1 ? maxW : aP.Width(iToast, fs) + U(32);
    TInt th = lines * fs * 135 / 100 + U(24);
    TInt y2 = H() - TabH(*this) - U(100);
    TInt x1 = (W() - tw) / 2;
    aP.RRect(x1, y2 - th, x1 + tw, y2, U(10), 0xE3E2E9);
    aP.Wrap(iToast, x1 + U(16), y2 - th + U(12), tw - U(32), fs, 0x1B1D23, 3, EFalse, 0, ETrue);
    }

// ------------------------------------------------------------------ helpers for screens
void CClockView::DrawToggle(TUiPainter& aP, TInt x, TInt y, TBool aOn)
    {
    TInt w = U(52), h = U(32);
    if (aOn)
        {
        aP.RRect(x, y, x + w, y + h, h / 2, KUiTrackOn);
        aP.Circle(x + w - h / 2, y + h / 2, U(12), KUiKnobOn);
        aP.Icon(EIcCheck, x + w - h / 2, y + h / 2, U(12), KUiTrackOn);
        }
    else
        {
        aP.RRect(x, y, x + w, y + h, h / 2, KUiKnobOff);
        aP.RRect(x + U(2), y + U(2), x + w - U(2), y + h - U(2), h / 2 - U(2), KUiTrackOff);
        aP.Circle(x + h / 2, y + h / 2, U(8), KUiKnobOff);
        }
    }

void CClockView::DrawPill(TUiPainter& aP, const TRect& aBox, const TDesC& aText, TUint32 aBg, TUint32 aFg,
                          TInt aSize, TInt aIcon)
    {
    aP.RRect(aBox.iTl.iX, aBox.iTl.iY, aBox.iBr.iX, aBox.iBr.iY, aBox.Height() / 2, aBg);
    TInt tw = aP.Width(aText, aSize, ETrue);
    TInt iw = aIcon != EIcNone ? aSize + U(8) : 0;
    TInt x = aBox.Center().iX - (tw + iw) / 2;
    if (aIcon != EIcNone) aP.Icon(aIcon, x + aSize / 2, aBox.Center().iY, aSize, aFg);
    aP.Text(x + iw, aBox.Center().iY - aSize * 55 / 100, aText, aFg, aSize, ETrue);
    }

TInt CClockView::TimeWidth(TUiPainter& aP, TInt aHh, TInt aMm, TInt aH, TInt aAmPmSize)
    {
    char d[16], a[8];
    Text td(d, sizeof(d)), ta(a, sizeof(a));
    fmtClock(aHh, aMm, S().h24, td, ta);
    TInt w = TUiPainter::DigitsWidth(d, aH);
    if (ta.len())
        {
        TBuf<4> am;
        Utf8(a, am);
        w += U(6) + aP.Width(am, aAmPmSize);
        }
    return w;
    }

void CClockView::DrawTime(TUiPainter& aP, TInt x, TInt y, TInt aHh, TInt aMm, TInt aH, TInt aWeight,
                          TUint32 aCol, TInt aAmPmSize)
    {
    char d[16], a[8];
    Text td(d, sizeof(d)), ta(a, sizeof(a));
    fmtClock(aHh, aMm, S().h24, td, ta);
    TInt w = aP.Digits(x, y, d, aH, aWeight, aCol);
    if (ta.len())
        {
        TBuf<4> am;
        Utf8(a, am);
        // am / pm sits on the digits' baseline
        aP.Text(x + w + U(6), y + aH - aAmPmSize * 92 / 100, am, aCol, aAmPmSize);
        }
    }

// ------------------------------------------------------------------ navigation
void CClockView::Push(CScreen* aPage)
    {
    if (iPages.Append(aPage) != KErrNone) { delete aPage; return; }
    aPage->Activated();
    UpdateVolumeKeys();
    Redraw();
    }

void CClockView::Pop()
    {
    TInt n = iPages.Count();
    if (!n) return;
    CScreen* s = iPages[n - 1];
    iPages.Remove(n - 1);
    delete s;
    Active()->Activated();
    UpdateVolumeKeys();
    Redraw();
    }

void CClockView::SetTab(TInt aTab)
    {
    if (aTab < 0 || aTab >= ETabCount) return;
    while (iPages.Count()) Pop();
    if (aTab != iTab)
        {
        iTab = aTab;
        S().tab = aTab;
        iTabAnim.Start(Now(), 220000);
        iRoots[iTab]->Activated();
        iClock->Save();
        }
    Redraw();
    }

void CClockView::Toast(const TDesC& aText)
    {
    iToast.Copy(aText.Left(iToast.MaxLength()));
    iToastUntil = Now() + 3500000;
    Redraw();
    }

void CClockView::ToastUtf8(const char* aText)
    {
    TBuf<96> b;
    Utf8(aText, b);
    Toast(b);
    }

void CClockView::Exit()
    {
    iClock->Save();
    TRAP_IGNORE(CEikonEnv::Static()->EikAppUi()->HandleCommandL(EEikCmdExit));
    }

void CClockView::ClockChanged()
    {
    // (also called while the clock model starts up, before the screens exist)
    for (TInt i = 0; i < ETabCount; i++) if (iRoots[i]) iRoots[i]->ClockChanged();
    for (TInt i = 0; i < iPages.Count(); i++) iPages[i]->ClockChanged();
    Redraw();
    }

void CClockView::ClockNote(const TDesC& aText)
    {
    Toast(aText);
    }

void CClockView::StartVolumeKeys()
    {
    if (!iVol) return;
    TInt err = iVol->Start();
    iVolOn = err == KErrNone;
    if (err != KErrNone) UiLog(_L("view: volume keys start %d"), err);
    }

// RetroClock holds the volume keys only where they do something here: an alarm's sound page
// and editor, and while something rings; elsewhere (and in the background) they stay the
// phone's, for music and calls
void CClockView::UpdateVolumeKeys()
    {
    if (!iVol) return;
    TBool want = (iFg && Active()->WantsVolumeKeys()) || iClock->RingingAlarm() || iClock->Ringing();
    if (want && !iVolOn) StartVolumeKeys();
    else if (!want && iVolOn) { iVol->Stop(); iVolOn = EFalse; }
    }

// The volume keys: while an alarm or timer rings they set how loud it is (this ring only);
// otherwise the screen on top may use them (an alarm's volume on its sound page and editor).
void CClockView::VolumeKey(TInt aDir)
    {
    TInt v = iClock->RingVolumeStep(aDir);
    if (v > 0)
        {
        TBuf<24> t;
        t.Format(_L("Volume %d"), v);
        Toast(t);
        return;
        }
    if (Active()->VolumeKey(aDir)) Redraw();
    }

void CClockView::ToFront()
    {
    CEikonEnv* env = CEikonEnv::Static();
    TApaTask task(env->WsSession());
    task.SetWgId(env->RootWin().Identifier());
    task.BringToForeground();
    }

// A ringing alarm takes the keylock off (without the phone's note), so Snooze and Stop can
// be tapped at once; it goes back on when the alarm ends.
void CClockView::KeyLock(TBool aOff)
    {
    RAknKeyLock lock;
    if (lock.Connect() != KErrNone) return;
    if (aOff && lock.IsKeyLockEnabled())
        {
        lock.DisableWithoutNote();
        iUnlocked = ETrue;
        }
    else if (!aOff && iUnlocked)
        {
        lock.EnableWithoutNote();
        iUnlocked = EFalse;
        }
    lock.Close();
    }

void CClockView::AlarmRinging(TInt aAlarmId)
    {
    ToFront();
    KeyLock(ETrue);
    StartVolumeKeys();
    iTones->StopPreview();
    iPickOn = EFalse;
    iMenuOn = EFalse;
    if (Active()->RingAlarmId()) Pop();
    CScreen* page = NULL;
    TRAPD(err, page = NewRingPageL(*this, aAlarmId));
    if (err == KErrNone) Push(page);
    Redraw();
    }

void CClockView::AlarmDone()
    {
    // close the ring page wherever it is (a page may have been opened over it)
    for (TInt i = iPages.Count() - 1; i >= 0; i--)
        if (iPages[i]->RingAlarmId())
            {
            CScreen* s = iPages[i];
            iPages.Remove(i);
            delete s;
            }
    Active()->Activated();
    KeyLock(EFalse);
    UpdateVolumeKeys();
    Redraw();
    }

void CClockView::TimerDone(TInt /*aTimerId*/)
    {
    // bring the app to the front, the keylock off (as for an alarm), and show the timers
    ToFront();
    KeyLock(ETrue);
    StartVolumeKeys();
    iTones->StopPreview();
    if (iPickOn) iPickOn = EFalse;
    iMenuOn = EFalse;
    SetTab(ETabTimers);
    Redraw();
    }

// ------------------------------------------------------------------ menu
void CClockView::Menu(CScreen* aOwner, TInt aId, const TDesC* const* aOptions, TInt aN, TInt aY)
    {
    iMenuOwner = aOwner;
    iMenuId = aId;
    iMenuN = Min(aN, 4);
    for (TInt i = 0; i < iMenuN; i++) iMenuOpt[i].Copy(aOptions[i]->Left(iMenuOpt[i].MaxLength()));
    iMenuY = aY;
    iMenuPress = -1;
    iMenuOn = ETrue;
    Redraw();
    }

static TRect MenuRect(const CClockView& v, TInt aN, TInt aY)
    {
    TInt w = v.U(200), rh = v.U(50);
    TInt y = aY;
    if (y + aN * rh + v.U(16) > v.H()) y = v.H() - aN * rh - v.U(16);
    return TRect(v.W() - v.U(10) - w, y, v.W() - v.U(10), y + aN * rh + v.U(16));
    }

void CClockView::RenderMenu(TUiPainter& aP)
    {
    TRect r = MenuRect(*this, iMenuN, iMenuY);
    aP.RRect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, U(12), KUiCard2);
    TInt rh = U(50);
    for (TInt i = 0; i < iMenuN; i++)
        {
        TInt y = r.iTl.iY + U(8) + i * rh;
        if (i == iMenuPress) aP.Rect(r.iTl.iX, y, r.iBr.iX, y + rh, KUiLine);
        aP.Text(r.iTl.iX + U(20), y + rh / 2 - U(10), iMenuOpt[i], KUiFg, U(17));
        }
    }

void CClockView::MenuTouch(TInt aType, const TPoint& aPt)
    {
    TRect r = MenuRect(*this, iMenuN, iMenuY);
    TInt rh = U(50);
    TInt i = r.Contains(aPt) ? (aPt.iY - r.iTl.iY - U(8)) / rh : -1;
    if (i >= iMenuN) i = -1;
    if (aType != ETouchUp) { iMenuPress = i; Redraw(); return; }
    iMenuOn = EFalse;
    iMenuPress = -1;
    Redraw();
    if (i < 0) return;
    if (iMenuOwner) { iMenuOwner->MenuChosen(iMenuId, i); return; }
    // the view's own menu (the button at the top right): Settings, Exit
    if (i == 0)
        {
        CScreen* page = NULL;
        TRAPD(err, page = NewSettingsL(*this));
        if (err == KErrNone) Push(page);
        }
    else Exit();
    }

// ------------------------------------------------------------------ time picker
// card layout
struct TPick
    {
    TRect card, hourBox, minBox, amBox, pmBox, cancel, ok, swap;
    TRect keys[12];             // 1..9, (none), 0, backspace
    TPoint centre;
    TInt r;
    };

static void PickLayout(const CClockView& v, TBool aH24, TPick& k)
    {
    TInt cw = v.W() - v.U(32), ch = v.U(480);
    TInt x = v.U(16), y = (v.H() - ch) / 2;
    k.card.SetRect(x, y, x + cw, y + ch);
    TInt by = y + v.U(52), bh = v.U(76), bw = v.U(100);
    TInt total = 2 * bw + v.U(24) + (aH24 ? 0 : v.U(12) + v.U(56));
    TInt bx = x + (cw - total) / 2;
    k.hourBox.SetRect(bx, by, bx + bw, by + bh);
    k.minBox.SetRect(bx + bw + v.U(24), by, bx + 2 * bw + v.U(24), by + bh);
    TInt ax = k.minBox.iBr.iX + v.U(12);
    k.amBox.SetRect(ax, by, ax + v.U(56), by + bh / 2);
    k.pmBox.SetRect(ax, by + bh / 2, ax + v.U(56), by + bh);
    k.r = v.U(120);
    k.centre = TPoint(x + cw / 2, by + bh + v.U(24) + k.r);
    TInt yb = y + ch - v.U(56);
    k.ok.SetRect(x + cw - v.U(96), yb, x + cw - v.U(16), yb + v.U(44));
    k.cancel.SetRect(k.ok.iTl.iX - v.U(108), yb, k.ok.iTl.iX - v.U(8), yb + v.U(44));
    k.swap.SetRect(x + v.U(12), yb, x + v.U(60), yb + v.U(44));
    // keypad under the boxes and their names
    TInt ky = by + bh + v.U(36), kh = (yb - v.U(8) - ky) / 4;
    TInt kx = x + v.U(20), kw = (cw - v.U(40)) / 3;
    for (TInt i = 0; i < 12; i++)
        {
        TInt c = i % 3, r = i / 3;
        k.keys[i].SetRect(kx + c * kw, ky + r * kh, kx + (c + 1) * kw, ky + (r + 1) * kh);
        }
    }

void CClockView::PickTime(CScreen* aOwner, TInt aId, TInt aHh, TInt aMm, const TDesC& aTitle)
    {
    iPickOwner = aOwner;
    iPickId = aId;
    iPickH = aHh;
    iPickM = aMm;
    iPickMinutes = EFalse;
    iPickKeys = EFalse;
    entryStart(iEntry, aHh, aMm, S().h24);
    iPickTitle.Copy(aTitle.Left(iPickTitle.MaxLength()));
    iPickPress = 0;
    iPickOn = ETrue;
    Redraw();
    }

// position of dial number i (0..11, 0 at the top) at radius r
static TPoint DialPos(const TPoint& c, TInt r, TInt i)
    {
    TReal a = (TReal)i * 3.14159265358979 / 6.0;
    TReal s = 0, co = 0;
    Math::Sin(s, a);
    Math::Cos(co, a);
    return TPoint(c.iX + (TInt)(r * s + (s >= 0 ? 0.5 : -0.5)), c.iY - (TInt)(r * co + (co >= 0 ? 0.5 : -0.5)));
    }

void CClockView::RenderPicker(TUiPainter& aP)
    {
    // dim what is under it
    {
    TBmpLock lock(*iBack->Bitmap());
    Image im = BmpImage(*iBack->Bitmap());
    if (im.px)
        for (TInt y = 0; y < im.h; y++)
            {
            u32* row = im.px + y * im.stride;
            for (TInt x = 0; x < im.w; x++) row[x] = (row[x] >> 2) & 0x3F3F3F;
            }
    }
    TBool h24 = S().h24;
    TPick k;
    PickLayout(*this, h24, k);
    aP.RRect(k.card.iTl.iX, k.card.iTl.iY, k.card.iBr.iX, k.card.iBr.iY, U(28), KUiCard);
    aP.Text(k.card.iTl.iX + U(24), k.card.iTl.iY + U(20), iPickTitle, KUiSub, U(14));
    // hour and minute boxes
    char hb[4], mb[4];
    Text th(hb, sizeof(hb)), tm(mb, sizeof(mb));
    TInt ph = iPickKeys ? iEntry.hh : iPickH, pm = iPickKeys ? iEntry.mm : iPickM;
    TBool onMin = iPickKeys ? iEntry.minutes : iPickMinutes;
    TInt hd = h24 ? ph : (ph % 12 ? ph % 12 : 12);
    th.num(hd, h24 ? 2 : 1);
    tm.num(pm, 2);
    if (iPickKeys && iEntry.buf[0])
        {
        // digits typed so far stand in the box
        Text& tt = onMin ? tm : th;
        tt.clear();
        tt.add(iEntry.buf);
        }
    TRect* boxes[2] = { &k.hourBox, &k.minBox };
    const char* txt[2] = { hb, mb };
    for (TInt i = 0; i < 2; i++)
        {
        TBool sel = (i == 1) == onMin;
        TRect& b = *boxes[i];
        aP.RRect(b.iTl.iX, b.iTl.iY, b.iBr.iX, b.iBr.iY, U(10), sel ? KUiPill : KUiCard2);
        if (sel && iPickKeys) aP.RFrame(b.iTl.iX, b.iTl.iY, b.iBr.iX, b.iBr.iY, U(10), KUiAcc, U(2));
        TInt dh = U(48);
        TInt w = TUiPainter::DigitsWidth(txt[i], dh);
        aP.Digits(b.Center().iX - w / 2, b.Center().iY - dh / 2, txt[i], dh, kVfRegular, sel ? KUiAcc : KUiFg);
        }
    aP.Digits(k.hourBox.iBr.iX + U(6), k.hourBox.Center().iY - U(24), ":", U(48), kVfRegular, KUiFg);
    if (!h24)
        {
        TBool isPm = ph >= 12;
        aP.RFrame(k.amBox.iTl.iX, k.amBox.iTl.iY, k.amBox.iBr.iX, k.pmBox.iBr.iY, U(8), KUiLine, U(1));
        TRect* ap[2] = { &k.amBox, &k.pmBox };
        _LIT(KAm, "AM"); _LIT(KPm, "PM");
        for (TInt i = 0; i < 2; i++)
            {
            TBool sel = (i == 1) == isPm;
            TRect& b = *ap[i];
            if (sel) aP.RRect(b.iTl.iX + U(1), b.iTl.iY + U(1), b.iBr.iX - U(1), b.iBr.iY - U(1), U(7), KUiPill);
            aP.TextCentre(b.Center().iX, b.Center().iY - U(9), i ? KPm() : KAm(), sel ? KUiAcc : KUiSub, U(15), ETrue);
            }
        }
    _LIT(KCancel, "Cancel"); _LIT(KOk, "OK");
    if (iPickPress == 1) aP.RRect(k.cancel.iTl.iX, k.cancel.iTl.iY, k.cancel.iBr.iX, k.cancel.iBr.iY, U(22), KUiCard2);
    if (iPickPress == 2) aP.RRect(k.ok.iTl.iX, k.ok.iTl.iY, k.ok.iBr.iX, k.ok.iBr.iY, U(22), KUiCard2);
    if (iPickPress == 9) aP.Circle(k.swap.Center().iX, k.swap.Center().iY, U(22), KUiCard2);
    aP.TextCentre(k.cancel.Center().iX, k.cancel.Center().iY - U(10), KCancel, KUiAcc, U(16), ETrue);
    aP.TextCentre(k.ok.Center().iX, k.ok.Center().iY - U(10), KOk, KUiAcc, U(16), ETrue);
    // the switch: a keyboard to type the time, a clock face to go back to the dial
    aP.Icon(iPickKeys ? EIcClockFace : EIcKeyboard, k.swap.Center().iX, k.swap.Center().iY, U(24), KUiSub);
    if (iPickKeys)
        {
        _LIT(KHour, "Hour"); _LIT(KMinute, "Minute");
        aP.Text(k.hourBox.iTl.iX + U(2), k.hourBox.iBr.iY + U(6), KHour, KUiSub, U(13));
        aP.Text(k.minBox.iTl.iX + U(2), k.minBox.iBr.iY + U(6), KMinute, KUiSub, U(13));
        for (TInt i = 0; i < 12; i++)
            {
            if (i == 9) continue;
            TRect& b = k.keys[i];
            TPoint c = b.Center();
            if (iPickPress == 20 + i)
                aP.RRect(b.iTl.iX + U(4), b.iTl.iY + U(3), b.iBr.iX - U(4), b.iBr.iY - U(3), U(20), KUiCard2);
            if (i == 11) { aP.Icon(EIcBackspace, c.iX, c.iY, U(26), KUiFg); continue; }
            TBuf<2> d;
            d.Num(i == 10 ? 0 : i + 1);
            aP.TextCentre(c.iX, c.iY - U(13), d, KUiFg, U(26));
            }
        return;
        }
    // dial
    aP.Circle(k.centre.iX, k.centre.iY, k.r, KUiCard2);
    TInt nr = k.r - U(24);
    TInt selIdx, selR;
    if (iPickMinutes) { selIdx = -1; selR = nr; }
    else if (h24 && (iPickH == 0 || iPickH > 12)) { selIdx = iPickH == 0 ? 0 : iPickH - 12; selR = nr - U(40); }
    else { selIdx = iPickH % 12; selR = nr; }
    // hand to the chosen value
    TPoint hand;
    if (iPickMinutes)
        {
        TReal a = (TReal)iPickM * 3.14159265358979 / 30.0, s = 0, co = 0;
        Math::Sin(s, a);
        Math::Cos(co, a);
        hand = TPoint(k.centre.iX + (TInt)(nr * s), k.centre.iY - (TInt)(nr * co));
        }
    else hand = DialPos(k.centre, selR, selIdx);
    TPoint line[2] = { k.centre, hand };
    aP.Lines(line, 2, KUiAcc, U(2));
    aP.Circle(k.centre.iX, k.centre.iY, U(4), KUiAcc);
    aP.Circle(hand.iX, hand.iY, U(20), KUiAcc);
    for (TInt i = 0; i < 12; i++)
        {
        TBuf<4> t;
        TPoint p = DialPos(k.centre, nr, i);
        TBool sel;
        if (iPickMinutes) { t.Format(_L("%02d"), i * 5); sel = iPickM == i * 5; }
        else { t.Num(i ? i : 12); sel = selR == nr && selIdx == i; }
        aP.TextCentre(p.iX, p.iY - U(9), t, sel ? KUiOnAcc : KUiFg, U(16));
        if (h24 && !iPickMinutes)
            {
            TPoint q = DialPos(k.centre, nr - U(40), i);
            TBuf<4> u;
            u.Format(_L("%02d"), i ? i + 12 : 0);
            TBool s2 = selR != nr && selIdx == i;
            aP.TextCentre(q.iX, q.iY - U(8), u, s2 ? KUiOnAcc : KUiSub, U(13));
            }
        }
    }

// sets the hour or minute from a touch on the dial; ETrue when it was on the dial
TBool CClockView::PickerDial(const TPoint& aPt, TBool aFinal)
    {
    TPick k;
    PickLayout(*this, S().h24, k);
    TInt dx = aPt.iX - k.centre.iX, dy = aPt.iY - k.centre.iY;
    TInt d2 = dx * dx + dy * dy;
    if (d2 > (k.r + U(20)) * (k.r + U(20))) return EFalse;
    TReal ang = 0;
    Math::ATan(ang, (TReal)dx, (TReal)-dy);          // 0 at 12 o'clock, clockwise
    if (ang < 0) ang += 2 * 3.14159265358979;
    if (iPickMinutes)
        {
        TInt m = (TInt)(ang * 30.0 / 3.14159265358979 + 0.5) % 60;
        iPickM = m;
        }
    else
        {
        TInt i = (TInt)(ang * 6.0 / 3.14159265358979 + 0.5) % 12;
        TInt nr = k.r - U(24);
        TBool inner = S().h24 && d2 < (nr - U(20)) * (nr - U(20));
        if (S().h24) iPickH = inner ? (i ? i + 12 : 0) : (i ? i : 12);
        else iPickH = (i % 12) + (iPickH >= 12 ? 12 : 0);
        if (aFinal) iPickMinutes = ETrue;      // like Android: on to the minutes
        }
    return ETrue;
    }

void CClockView::PickerKeys(TBool aOn)
    {
    if (aOn == iPickKeys) return;
    if (aOn)
        {
        entryStart(iEntry, iPickH, iPickM, S().h24);
        iEntry.minutes = iPickMinutes;
        }
    else
        {
        entryCommit(iEntry);
        iPickH = iEntry.hh;
        iPickM = iEntry.mm;
        iPickMinutes = iEntry.minutes;
        }
    iPickKeys = aOn;
    }

void CClockView::PickerTouch(TInt aType, const TPoint& aPt)
    {
    TPick k;
    PickLayout(*this, S().h24, k);
    if (aType == ETouchDown)
        {
        iPickPress = 0;
        if (k.cancel.Contains(aPt)) iPickPress = 1;
        else if (k.ok.Contains(aPt)) iPickPress = 2;
        else if (k.swap.Contains(aPt)) iPickPress = 9;
        else if (!S().h24 && k.amBox.Contains(aPt)) iPickPress = 3;
        else if (!S().h24 && k.pmBox.Contains(aPt)) iPickPress = 4;
        else if (k.hourBox.Contains(aPt)) iPickPress = 5;
        else if (k.minBox.Contains(aPt)) iPickPress = 6;
        else if (iPickKeys)
            {
            for (TInt i = 0; i < 12; i++)
                if (i != 9 && k.keys[i].Contains(aPt)) iPickPress = 20 + i;
            if (!iPickPress && !k.card.Contains(aPt)) iPickPress = 8;
            }
        else if (PickerDial(aPt, EFalse)) iPickPress = 7;
        else if (!k.card.Contains(aPt)) iPickPress = 8;     // outside: cancel on release
        Redraw();
        return;
        }
    if (aType == ETouchMove)
        {
        if (iPickPress == 7) PickerDial(aPt, EFalse);
        if (iPickPress >= 20 && !k.keys[iPickPress - 20].Contains(aPt)) iPickPress = 0;
        Redraw();
        return;
        }
    switch (iPickPress)
        {
    case 1:
        if (k.cancel.Contains(aPt)) iPickOn = EFalse;
        break;
    case 8:
        if (!k.card.Contains(aPt)) iPickOn = EFalse;
        break;
    case 2:
        if (k.ok.Contains(aPt))
            {
            PickerKeys(EFalse);     // takes what was typed
            iPickOn = EFalse;
            if (iPickOwner) iPickOwner->TimePicked(iPickId, iPickH, iPickM);
            }
        break;
    case 9:
        if (k.swap.Contains(aPt)) PickerKeys(!iPickKeys);
        break;
    case 3:
        if (iPickKeys) entryAmPm(iEntry, EFalse);
        else if (iPickH >= 12) iPickH -= 12;
        break;
    case 4:
        if (iPickKeys) entryAmPm(iEntry, ETrue);
        else if (iPickH < 12) iPickH += 12;
        break;
    case 5: if (iPickKeys) entryBox(iEntry, EFalse); else iPickMinutes = EFalse; break;
    case 6: if (iPickKeys) entryBox(iEntry, ETrue); else iPickMinutes = ETrue; break;
    case 7: PickerDial(aPt, ETrue); break;
    default:
        if (iPickPress >= 20 && iPickPress < 32)
            {
            TInt i = iPickPress - 20;
            if (i == 11) entryBack(iEntry);
            else entryDigit(iEntry, i == 10 ? 0 : i + 1);
            }
        break;
        }
    iPickPress = 0;
    Redraw();
    }

// ------------------------------------------------------------------ input
void CClockView::HandlePointerEventL(const TPointerEvent& aEvent)
    {
    TInt type;
    switch (aEvent.iType)
        {
    case TPointerEvent::EButton1Down: type = ETouchDown; break;
    case TPointerEvent::EDrag: type = ETouchMove; break;
    case TPointerEvent::EButton1Up: type = ETouchUp; break;
    default: return;
        }
    TPoint pt = aEvent.iPosition;
    TInt64 t = Now();
    if (type == ETouchDown)
        {
        CScreen* s = Active();
        iTarget = ENone;
        if (iPickOn) iTarget = EPicker;
        else if (iMenuOn) iTarget = EMenu;
        else if (s->FullScreen()) iTarget = EContent;
        else if (pt.iY < TopH(*this))
            {
            if (s->Page() && pt.iX < U(64)) iTarget = EBack;
            else if (!s->Page() && pt.iX > W() - U(64)) iTarget = EMenuBtn;
            }
        else if (!s->Page() && pt.iY >= H() - TabH(*this)) iTarget = ETabs;
        else if (!s->Page() && s->Fab() && FabRect(*this).Contains(pt)) iTarget = EFab;
        else iTarget = EContent;
        }
    switch (iTarget)
        {
    case EPicker: PickerTouch(type, pt); break;
    case EMenu: MenuTouch(type, pt); break;
    case EContent: Active()->Touch(type, pt, t); break;
    case ETabs:
        {
        TInt i = Min(ETabCount - 1, pt.iX / (W() / ETabCount));
        iPressedTab = (type == ETouchUp || pt.iY < H() - TabH(*this)) ? -1 : i;
        if (type == ETouchUp && pt.iY >= H() - TabH(*this)) SetTab(i);
        Redraw();
        break;
        }
    case EFab:
        iFabDown = type != ETouchUp && FabRect(*this).Contains(pt);
        if (type == ETouchUp && FabRect(*this).Contains(pt)) Active()->FabPressed();
        Redraw();
        break;
    case EBack:
        if (type == ETouchUp && pt.iY < TopH(*this) && pt.iX < U(64)) Pop();
        break;
    case EMenuBtn:
        if (type == ETouchUp && pt.iY < TopH(*this) && pt.iX > W() - U(64))
            {
            _LIT(KSet, "Settings"); _LIT(KExit, "Exit");
            const TDesC* opts[2] = { &KSet, &KExit };
            Menu(NULL, 0, opts, 2, U(8));
            }
        Redraw();
        break;
    default:
        break;
        }
    if (type == ETouchUp) { iTarget = ENone; iPressedTab = -1; iFabDown = EFalse; }
    }

TKeyResponse CClockView::OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType)
    {
    if (aType != EEventKey) return EKeyWasNotConsumed;
    // the phone's few keys: no back key on the 808, but a keyboard or a remote may send one
    if (aKey.iCode == EKeyEscape || aKey.iCode == EKeyBackspace)
        {
        if (iPickOn) { iPickOn = EFalse; Redraw(); return EKeyWasConsumed; }
        if (iMenuOn) { iMenuOn = EFalse; Redraw(); return EKeyWasConsumed; }
        if (Active()->RingAlarmId()) return EKeyWasConsumed;     // Snooze or Stop it
        if (iPages.Count()) { Pop(); return EKeyWasConsumed; }
        }
    return EKeyWasNotConsumed;
    }
