// clockview: the one full-screen control. Owns the back buffer (composed on the CPU,
// then one BitBlt to the window), the frame clock (60 Hz only while something moves or a
// clock runs on screen), the five tabs and the pages pushed over them (city search, label,
// keypad, settings), the time picker, the menu, the toast, and routes touch.
#ifndef RC_CLOCKVIEW_H
#define RC_CLOCKVIEW_H
#include <coecntrl.h>
#include "ui_gfx.h"
#include "engine.h"
#include "clockmodel.h"
#include "volkeys.h"

class CClockView;
class CTones;

enum TTouchType { ETouchDown = 0, ETouchMove, ETouchUp };
enum TTab { ETabAlarms = 0, ETabWorld, ETabTimers, ETabStopwatch, ETabBedtime, ETabCount };

// a screen (tab root) or a page pushed over the tabs
class CScreen : public CBase
    {
public:
    CScreen(CClockView& aView) : iView(aView) {}
    // draw into the content area (between the top bar and the tab bar for tab roots,
    // below the top bar for pages)
    virtual void Draw(TUiPainter& aP, const TRect& aArea) = 0;
    virtual void Touch(TInt aType, const TPoint& aPt, TInt64 aT) = 0;
    virtual TBool Animate(TInt64 /*aNow*/) { return EFalse; }   // ETrue: more frames
    virtual TBool Live() const { return EFalse; }                // a running clock on screen: 60 Hz
    virtual void Title(TDes& aOut) const = 0;
    virtual TBool Fab() const { return EFalse; }                 // shows the + button
    virtual void FabPressed() {}
    virtual TBool Page() const { return EFalse; }                // pushed page: back arrow, no tabs
    virtual TBool FullScreen() const { return EFalse; }          // a page without the top bar
    virtual TInt RingAlarmId() const { return 0; }               // the ringing alarm's page
    virtual void TimePicked(TInt /*aId*/, TInt /*aHh*/, TInt /*aMm*/) {}
    virtual void MenuChosen(TInt /*aId*/, TInt /*aOption*/) {}
    virtual void Activated() {}
    virtual void ClockChanged() {}
    // the volume keys (+1 up, -1 down): ETrue when this screen used them
    virtual TBool VolumeKey(TInt /*aDir*/) { return EFalse; }
    // ETrue: the volume keys are RetroClock's while this is on top (else they stay the phone's)
    virtual TBool WantsVolumeKeys() const { return EFalse; }
protected:
    CClockView& iView;
    };

// a vertical list with kinetic scrolling and taps: screens draw and hit-test in
// content coordinates (y from the top of the list)
class CListScreen : public CScreen
    {
public:
    CListScreen(CClockView& aView) : CScreen(aView), iPressY(-1) {}
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    TBool Animate(TInt64 aNow);
protected:
    virtual TInt ContentHeight(TInt aW) = 0;
    virtual void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea) = 0;   // aTop: y of content 0
    virtual void Tap(const TPoint& aPt) = 0;            // content coordinates
    virtual void Pressed(const TPoint& /*aPt*/) {}      // finger down (content coordinates)
    TInt ScrollPos() const { return iScroll.Pos(); }
    void ScrollTo(TInt aY);
    TScroller iScroll;
    TRect iArea;
    TPoint iDownPt;
    TBool iDragging;
    TInt iPressY;           // content y under the finger, -1 none (pressed look)
    TPoint iPressPt;
    };

// on-screen QWERTY keyboard (labels, city search)
class TClockKeyboard
    {
public:
    TClockKeyboard() : iShift(EFalse), iNum(EFalse), iPressed(-1) {}
    TInt Height(TInt aW) const { return aW * 230 / 360; }
    void Draw(TUiPainter& aP, const TRect& aBox);
    // returns the key under aPt: a character, 8 backspace, 13 done, 0 none (shift / layout
    // keys are handled inside)
    TInt Touch(TInt aType, const TPoint& aPt, const TRect& aBox);
private:
    TInt KeyAt(const TPoint& aPt, const TRect& aBox, TRect& aKey) const;
    TBool iShift, iNum;
    TInt iPressed;
    };

class CClockView : public CCoeControl, public MFrameClient, public MClockObserver, public MVolKeyObserver
    {
public:
    static CClockView* NewL(RFs& aFs);
    ~CClockView();
    // ---- services for the screens
    TInt W() const { return iSize.iWidth; }
    TInt H() const { return iSize.iHeight; }
    TInt U(TInt v) const { return v * iSize.iWidth / 360; }
    CClock& Clock() { return *iClock; }
    CTones& Tones() { return *iTones; }
    TInt FirstWeekday() const;          // 0 Monday .. 6 Sunday, from the phone's settings
    gl::ClockState& S() { return iClock->S(); }
    CUiFonts& Fonts() { return *iFonts; }
    void Redraw();
    void Push(CScreen* aPage);          // takes ownership
    void Pop();
    void SetTab(TInt aTab);
    TInt Tab() const { return iTab; }
    void Toast(const TDesC& aText);
    void ToastUtf8(const char* aText);
    // time picker: answers aOwner->TimePicked(aId, hh, mm) on OK
    void PickTime(CScreen* aOwner, TInt aId, TInt aHh, TInt aMm, const TDesC& aTitle);
    // small menu of up to 4 options under the top bar; answers MenuChosen(aId, i)
    void Menu(CScreen* aOwner, TInt aId, const TDesC* const* aOptions, TInt aN, TInt aY);
    void Exit();
    TInt64 Now() const;                 // monotonic us
    // drawing helpers shared by the screens
    void DrawToggle(TUiPainter& aP, TInt x, TInt y, TBool aOn);     // 52 x 32 at (x, y)
    TRect ToggleRect(TInt x, TInt y) const { return TRect(x, y, x + U(52), y + U(32)); }
    void DrawTime(TUiPainter& aP, TInt x, TInt y, TInt aHh, TInt aMm, TInt aH, TInt aWeight,
                  TUint32 aCol, TInt aAmPmSize);                   // "6:00" + "am"
    TInt TimeWidth(TUiPainter& aP, TInt aHh, TInt aMm, TInt aH, TInt aAmPmSize);
    void DrawPill(TUiPainter& aP, const TRect& aBox, const TDesC& aText, TUint32 aBg, TUint32 aFg,
                  TInt aSize, TInt aIcon = EIcNone);
    // the UI is on screen (foreground): clocks tick
    void SetForeground(TBool aFg);
    void TimerDone(TInt aTimerId);
    void AlarmRinging(TInt aAlarmId);
    void AlarmDone();
    // listen to the volume keys again: the phone gives them to whoever asked last, so this
    // is called each time a sound starts and when RetroClock comes to the front
    void StartVolumeKeys();
    // takes or gives back the volume keys for the screen on top and anything ringing
    void UpdateVolumeKeys();
private:
    CClockView();
    void ConstructL(RFs& aFs);
    CScreen* Active();
    void Draw(const TRect& aRect) const;
    void SizeChanged();
    void HandlePointerEventL(const TPointerEvent& aEvent);
    TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType);
    void HandleResourceChange(TInt aType);
    void Frame();
    TInt MinGapUs();
    void Render();
    void RenderTopBar(TUiPainter& aP, CScreen* aS);
    void NowText(TDes& aOut);
    void RenderTabs(TUiPainter& aP);
    void RenderFab(TUiPainter& aP);
    void RenderPicker(TUiPainter& aP);
    void RenderMenu(TUiPainter& aP);
    void RenderToast(TUiPainter& aP);
    void PickerTouch(TInt aType, const TPoint& aPt);
    TBool PickerDial(const TPoint& aPt, TBool aFinal);
    void PickerKeys(TBool aOn);
    void MenuTouch(TInt aType, const TPoint& aPt);
    void CreateBuffersL();
    void ToFront();
    void KeyLock(TBool aOff);
    void StartFrames();
    void ScheduleTick();
    static TInt TickCb(TAny* aSelf);
    // MClockObserver
    void ClockChanged();
    void ClockNote(const TDesC& aText);
    // MVolKeyObserver
    void VolumeKey(TInt aDir);

    CClock* iClock;
    CTones* iTones;
    CVolKeys* iVol;             // the volume keys (NULL if the phone would not give them)
    TBool iVolOn;               // RetroClock has them now
    TSize iSize;
    CUiCanvas* iBack;
    CUiCanvas* iFontCanvas;
    CUiFonts* iFonts;
    CFrameTimer* iFrames;
    CPeriodic* iTick;
    TBool iFg;
    CScreen* iRoots[ETabCount];
    TInt iTab;
    RPointerArray<CScreen> iPages;
    TAnim iTabAnim;             // pill grows in on the new tab
    // touch
    enum TTarget { ENone = 0, EContent, ETabs, EFab, EMenuBtn, EBack, EPicker, EMenu };
    TInt iTarget;
    TInt iPressedTab;
    TBool iFabDown;
    // time picker
    TBool iPickOn;
    CScreen* iPickOwner;
    TInt iPickId;
    TInt iPickH, iPickM;
    TBool iPickMinutes;         // dial shows minutes
    TBuf<40> iPickTitle;
    TInt iPickPress;            // 1 cancel, 2 ok, 3 am, 4 pm, 5 hour, 6 minute, 7 dial,
                                // 9 dial / keypad switch, 20 + n keypad key n
    TBool iPickKeys;            // typing on the keypad instead of the dial
    gl::TimeEntry iEntry;       // what is typed (iPickKeys)
    // menu
    TBool iMenuOn;
    CScreen* iMenuOwner;
    TInt iMenuId;
    TBuf<32> iMenuOpt[4];
    TInt iMenuN;
    TInt iMenuY;
    TInt iMenuPress;
    // toast
    TBuf<96> iToast;
    TInt64 iToastUntil;
    TBool iDirty;
    TBool iUnlocked;            // the keylock was on and RetroClock took it off for a ring
    };
#endif
