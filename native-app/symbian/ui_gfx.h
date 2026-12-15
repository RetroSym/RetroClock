// ui_gfx: theme colours, font cache, painter over CFbsBitGc with smooth (anti-aliased)
// shapes, the clock's big stroked digits and its outline icons. From RetroGallery's
// painter; colours and icons are RetroClock's own. Font sizes in pixels, y = top of line.
#ifndef UI_GFX_H
#define UI_GFX_H
#include <e32base.h>
#include <gdi.h>
#include <fbs.h>
#include <bitdev.h>
#include <bitstd.h>

// ---- theme (0xRRGGBB): dark
const TUint32 KUiBg      = 0x111318;     // screen
const TUint32 KUiBar     = 0x1B1D23;     // tab bar
const TUint32 KUiCard    = 0x1E2026;     // cards
const TUint32 KUiCard2   = 0x2A2D35;     // raised / pressed card, chips
const TUint32 KUiWake    = 0x3D4A66;     // the wake-up alarm's card
const TUint32 KUiLine    = 0x343743;     // outlines
const TUint32 KUiFg      = 0xE5E4EA;     // main text
const TUint32 KUiSub     = 0xABAAB4;     // second line
const TUint32 KUiDim     = 0x74737D;     // off / hints
const TUint32 KUiAcc     = 0xDCC4F4;     // lilac: FAB, Start, selected
const TUint32 KUiOnAcc   = 0x2E1D42;     // text and icons on lilac
const TUint32 KUiPill    = 0x3F3654;     // the selected tab's pill
const TUint32 KUiTrackOn = 0xCFD8FF;     // toggle track when on
const TUint32 KUiKnobOn  = 0x1F2C5C;
const TUint32 KUiTrackOff= 0x24262D;
const TUint32 KUiKnobOff = 0x8F8E99;
const TUint32 KUiRing    = 0xB4C3F3;     // timer progress
const TUint32 KUiStop    = 0xF4A29E;     // Stop button
const TUint32 KUiOnStop  = 0x5C1715;
const TUint32 KUiErr     = 0xFF8A80;
const TUint32 KUiScrim   = 0x000000;

inline TRgb UiRgb(TUint32 c) { return TRgb((c >> 16) & 255, (c >> 8) & 255, c & 255); }
TUint32 UiBlend(TUint32 c1, TUint32 c2, TInt aPermille);   // c1*(1-a)+c2*a, a in 1/1000
TUint32 UiScale(TUint32 c, TInt aPermille);

enum TUiIcon
    {
    EIcNone = 0, EIcAlarm, EIcGlobe, EIcHourglass, EIcStopwatch, EIcBed, EIcPlus, EIcMore,
    EIcClose, EIcPlay, EIcPause, EIcBackspace, EIcSun, EIcTrash, EIcCheck, EIcDown, EIcUp,
    EIcBell, EIcSearch, EIcBack, EIcReset, EIcMoon, EIcLabel, EIcVibrate, EIcKeyboard, EIcClockFace,
    EIcChevron, EIcMusic, EIcPerson, EIcAlbum, EIcFolder
    };

namespace gl { class AaPath; }

// Fonts by (pixel size, bold), fetched once from a bitmap device.
class CUiFonts : public CBase
    {
public:
    static CUiFonts* NewL(CFbsBitmapDevice* aDevice);
    ~CUiFonts();
    CFont* Font(TInt aPx, TBool aBold);
private:
    enum { KMax = 24 };
    CFbsBitmapDevice* iDev;     // not owned (must outlive fonts)
    TFontSpec iBase;
    TInt iCount;
    TInt iPx[KMax];
    TBool iBold[KMax];
    CFont* iFont[KMax];
    };

class TUiPainter
    {
public:
    TUiPainter(CFbsBitGc& aGc, CUiFonts& aFonts, TInt aW);
    TInt U(TInt v) const { return v * iW / 360; }
    // The bitmap the gc draws into (EColor16MU): round shapes, lines, icons and digits
    // are then drawn with smooth edges. Without it they fall back to the gc's shapes.
    void SetTarget(CFbsBitmap* aBmp) { iTarget = aBmp; }
    void SetOrigin(const TPoint& aOrigin);
    void SetClip(const TRect& aRect);
    void NoClip();
    void Rect(TInt x1, TInt y1, TInt x2, TInt y2, TUint32 aCol);
    void RRect(TInt x1, TInt y1, TInt x2, TInt y2, TInt r, TUint32 aCol);
    // rounded outline, aW pixels wide, inside the box
    void RFrame(TInt x1, TInt y1, TInt x2, TInt y2, TInt r, TUint32 aCol, TInt aW);
    void Frame(TInt x1, TInt y1, TInt x2, TInt y2, TUint32 aCol);
    void Circle(TInt cx, TInt cy, TInt r, TUint32 aCol);
    void Ring(TInt cx, TInt cy, TInt r, TUint32 aCol, TInt aW);
    // part of a ring (centre line radius r, width aW, round ends) from 12 o'clock
    // clockwise over aPermille of the circle
    void Arc(TInt cx, TInt cy, TInt r, TInt aW, TInt aPermille, TUint32 aCol);
    void Poly(const TPoint* aPts, TInt aN, TUint32 aCol);
    void Lines(const TPoint* aPts, TInt aN, TUint32 aCol, TInt aW);
    void Text(TInt x, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TBool aBold = EFalse);
    void TextFit(TInt x, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TInt aMaxW, TBool aBold = EFalse);
    void TextCentre(TInt cx, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TBool aBold = EFalse);
    void TextRight(TInt x2, TInt y, const TDesC& aText, TUint32 aCol, TInt aSize, TBool aBold = EFalse);
    TInt Width(const TDesC& aText, TInt aSize, TBool aBold = EFalse);
    void Fit(const TDesC& aText, TInt aSize, TInt aMaxW, TBool aBold, TDes& aOut);
    TInt Wrap(const TDesC& aText, TInt x, TInt y, TInt aMaxW, TInt aSize, TUint32 aCol,
              TInt aMaxLines, TBool aBold, TInt aStep, TBool aDraw);
    // big stroked digits ("12:27", "00:04.09"): aH = digit height in pixels, weight
    // gl::kVfThin..kVfBold. Returns the width drawn. Characters outside 0-9 : . - are skipped.
    TInt Digits(TInt x, TInt y, const char* aText, TInt aH, TInt aWeight, TUint32 aCol);
    static TInt DigitsWidth(const char* aText, TInt aH);
    void Icon(TInt aIcon, TInt cx, TInt cy, TInt s, TUint32 aCol);
    CFbsBitGc& Gc() { return iGc; }
    CFbsBitmap* Target() { return iTarget; }
private:
    TBool Fill(gl::AaPath& aPath, TUint32 aCol);
    TBool PolyF(const TInt* aXy, TInt aN, TUint32 aCol);
    TBool LinesF(const TInt* aXy, TInt aN, TUint32 aCol, TInt aW256);
    CFbsBitGc& iGc;
    CUiFonts& iFonts;
    TInt iW;
    CFbsBitmap* iTarget;
    TPoint iOrigin;
    TRect iClip;            // device coordinates
    TBool iClipOn;
    };

// An offscreen bitmap with its device and gc.
class CUiCanvas : public CBase
    {
public:
    static CUiCanvas* NewL(const TSize& aSize, TDisplayMode aMode, TBool aWs = EFalse);
    ~CUiCanvas();
    CFbsBitmap* Bitmap() { return iBmp; }
    CFbsBitmapDevice* Device() { return iDev; }
    CFbsBitGc& Gc() { return *iGc; }
    TSize Size() const { return iBmp->SizeInPixels(); }
private:
    CFbsBitmap* iBmp;
    CFbsBitmapDevice* iDev;
    CFbsBitGc* iGc;
    };

// UTF-8 -> UTF-16 into a new HBufC (NULL-safe: empty text for NULL)
HBufC* UiFromUtf8L(const char* aUtf8);
HBufC* UiFromUtf8L(const TDesC8& aUtf8);
// UTF-8 -> UTF-16 into a fixed buffer (cut when full)
void UiUtf8(const char* aUtf8, TDes& aOut);
// UTF-16 -> UTF-8, 0-terminated, cut on a character boundary when full
void UiToUtf8(const TDesC& aText, char* aOut, TInt aCap);
#endif
