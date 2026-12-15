// hgfx: host bitmaps, fonts (FreeType), a bitmap gc, and the cone/eikon/alarm/audio
// classes RetroClock's view touches. See hsym.h.
#ifndef HGFX_H
#define HGFX_H
#include "hsym.h"
class CFont { public: CFont(TInt aPx, TBool aBold); ~CFont(); TInt TextWidthInPixels(const TDesC&) const; TInt HeightInPixels() const { return iPx; } TInt AscentInPixels() const; TInt DescentInPixels() const; TInt FontMaxHeight() const { return iPx; } TInt FontMaxAscent() const { return AscentInPixels(); }
  TInt TextCount(const TDesC&, TInt) const; TInt FontMaxDescent() const { return DescentInPixels(); } TInt CharWidthInPixels(TChar) const; class TFontSpec FontSpecInTwips() const; void* iFace; TInt iPx; TBool iBold; };
class TFontStyle { public: TFontStyle() : iBold(0) {} void SetStrokeWeight(TInt w) { iBold = w; } void SetBitmapType(TInt) {} TInt iBold; };
enum { EStrokeWeightNormal = 0, EStrokeWeightBold = 1, EAntiAliasedGlyphBitmap = 2, EMonochromeGlyphBitmap = 1 };
class TTypeface { public: TBuf<24> iName; };
class TFontSpec { public: TFontSpec() : iHeight(0) {} TFontSpec(const TDesC&, TInt h) : iHeight(h) {} TTypeface iTypeface; TInt iHeight; TFontStyle iFontStyle; };
class CFbsBitmap : public CBase { public: CFbsBitmap() : iPx(0) {} ~CFbsBitmap() { free(iPx); } TInt Create(const TSize& s, TDisplayMode m) { iSize = s; iMode = m; free(iPx); iPx = (TUint32*)calloc(s.iWidth * s.iHeight, 4); return 0; }
  TSize SizeInPixels() const { return iSize; } TUint32* DataAddress() const { return iPx; } void LockHeap(TBool = EFalse) const {} void UnlockHeap(TBool = EFalse) const {} TDisplayMode DisplayMode() const { return iMode; }
  static TInt ScanLineLength(TInt w, TDisplayMode) { return w * 4; } TInt Handle() const { return 1; } TInt DataStride() const { return iSize.iWidth * 4; } TSize iSize; TDisplayMode iMode; TUint32* iPx; };
class RWsSession : public RHandleBase { public: TInt Connect() { return 0; } void Flush() {} };
class CWsBitmap : public CFbsBitmap { public: CWsBitmap() {} CWsBitmap(RWsSession&) {} };
class CGraphicsContext { public: enum TPenStyle { ENullPen, ESolidPen }; enum TFillRule { EAlternate, EWinding }; enum TBrushStyle { ENullBrush, ESolidBrush }; enum TDrawMode { EDrawModePEN, EDrawModeWriteAlpha }; enum TTextAlign { ELeft, ECenter, ERight }; };
class CBitmapContext : public CGraphicsContext { public: CBitmapContext() : iBmp(0), iPenStyle(ESolidPen), iBrushStyle(ENullBrush), iFont(0), iClipOn(0), iPenW(1) {}
  void SetPenStyle(TPenStyle s) { iPenStyle = s; } void SetBrushStyle(TBrushStyle s) { iBrushStyle = s; } void SetPenColor(const TRgb& c) { iPen = c; } void SetBrushColor(const TRgb& c) { iBrush = c; } void DrawRect(const TRect&); void DrawRoundRect(const TRect& r, const TSize&) { DrawRect(r); } void DrawEllipse(const TRect& r) { DrawRect(r); }
  void DrawLine(const TPoint&, const TPoint&) {} void DrawPolygon(const TPoint*, TInt, TInt = 0) {} void UseFont(const CFont* f) { iFont = f; } void DiscardFont() { iFont = 0; } void DrawText(const TDesC&, const TPoint&); void DrawText(const TDesC& t, const TRect& r, TInt b, TTextAlign = ELeft, TInt = 0) { DrawText(t, TPoint(r.iTl.iX, r.iTl.iY + b)); }
  void SetClippingRect(const TRect& r) { iClip = r; iClip.Move(iOrigin); iClipOn = 1; } void CancelClippingRect() { iClipOn = 0; } void SetOrigin(const TPoint& p = TPoint()) { iOrigin = p; } void SetPenSize(const TSize& s) { iPenW = s.iWidth; } void Clear() { } void Clear(const TRect&) {}
  void BitBlt(const TPoint&, const CFbsBitmap*); void BitBlt(const TPoint&, const CFbsBitmap*, const TRect&); void SetDrawMode(TDrawMode) {} void Reset() { iClipOn = 0; iOrigin = TPoint(); } void DrawPolyLine(const TPoint*, TInt) {} void SetUnderlineStyle(TInt) {} void SetFaded(TBool) {}
  CFbsBitmap* iBmp; TPenStyle iPenStyle; TBrushStyle iBrushStyle; TRgb iPen, iBrush; const CFont* iFont; TRect iClip; TBool iClipOn; TPoint iOrigin; TInt iPenW;
  protected: void Blend(TInt x, TInt y, TUint32 c, TInt a); };
class CFbsBitmapDevice;
class CFbsBitGc : public CBitmapContext { public: static CFbsBitGc* NewL() { return new CFbsBitGc; } void Activate(CFbsBitmapDevice*); };
class CFbsBitmapDevice : public CBase { public: static CFbsBitmapDevice* NewL(CFbsBitmap* b) { CFbsBitmapDevice* d = new CFbsBitmapDevice; d->iBmp = b; return d; } TInt CreateContext(CFbsBitGc*& g) { g = new CFbsBitGc; g->iBmp = iBmp; return 0; }
  TInt GetNearestFontToDesignHeightInPixels(CFont*& f, const TFontSpec& s) { f = new CFont(s.iHeight, s.iFontStyle.iBold); return 0; } TInt GetNearestFontInPixels(CFont*& f, const TFontSpec& s) { return GetNearestFontToDesignHeightInPixels(f, s); } void ReleaseFont(CFont* f) { delete f; } TInt Resize(const TSize&) { return 0; } CFbsBitmap* iBmp; };
inline void CFbsBitGc::Activate(CFbsBitmapDevice* d) { iBmp = d->iBmp; }
class CWindowGc : public CBitmapContext { };
class RWindowGroup { public: TInt Identifier() const { return 1; } };
class RWindow { };
struct TPointerEvent { enum TType { EButton1Down, EButton1Up, EButton2Down, EButton2Up, EDrag, EMove, EButtonRepeat, ESwitchOn }; TType iType; TUint iModifiers; TPoint iPosition; TPoint iParentPosition; };
struct TKeyEvent { TUint iCode; TInt iScanCode; TUint iModifiers; TInt iRepeats; };
enum TEventCode { EEventNull, EEventKey, EEventKeyUp, EEventKeyDown };
enum TKeyResponse { EKeyWasNotConsumed, EKeyWasConsumed };
enum TKeyCode { EKeyNull = 0, EKeyBackspace = 8, EKeyTab = 9, EKeyEnter = 13, EKeyEscape = 27, EKeyDevice3 = 0xF842, EKeyLeftArrow = 0xF807, EKeyRightArrow, EKeyUpArrow, EKeyDownArrow, EKeyIncVolume = 0xF8A0, EKeyDecVolume };
class CEikAppUi;
class CCoeEnv { public: static CCoeEnv* Static(); RWsSession& WsSession() { return iWs; } RWindowGroup& RootWin() { return iRoot; } RFs& FsSession() { return iFs; } const CFont* NormalFont() const; RWsSession iWs; RWindowGroup iRoot; RFs iFs; };
class CEikonEnv : public CCoeEnv { public: static CEikonEnv* Static(); CEikAppUi* EikAppUi() const { return 0; } };
class CCoeControl : public CBase { public: CCoeControl(); virtual ~CCoeControl() {} void CreateWindowL() {} void SetExtentToWholeScreen(); void SetRect(const TRect& r) { iRect = r; SizeChanged(); } TRect Rect() const { return iRect; } TSize Size() const { return iRect.Size(); } void EnableDragEvents() {} void ActivateL() {} void DrawNow() const; void DrawDeferred() const { DrawNow(); }
  virtual void Draw(const TRect&) const {} virtual void SizeChanged() {} virtual void HandlePointerEventL(const TPointerEvent&) {} virtual TKeyResponse OfferKeyEventL(const TKeyEvent&, TEventCode) { return EKeyWasNotConsumed; } virtual void HandleResourceChange(TInt) {} CWindowGc& SystemGc() const; RWindow& Window() const { static RWindow w; return w; } void MakeVisible(TBool) {} void SetFocus(TBool) {}
  protected: CCoeEnv* iCoeEnv; TRect iRect; };
const TInt KEikDynamicLayoutVariantSwitch = 0x101F8121;
enum { EEikCmdExit = 0x100 };
enum { EAknSoftkeyExit = 0x3001, EAknCmdExit = 0x3002, EAknEnableSkin = 0x1000, EAppOrientationPortrait = 0x2000 };
class CEikAppUi : public CBase { public: virtual void HandleCommandL(TInt) {} virtual void HandleForegroundEventL(TBool) {} void Exit() {} void AddToStackL(CCoeControl*) {} void RemoveFromStack(CCoeControl*) {} };
class TApaTask { public: TApaTask(RWsSession&) {} void SetWgId(TInt) {} void BringToForeground() {} void SendToBackground() {} TBool Exists() const { return ETrue; } };
// ---- alarm server: refuses (the app then runs without it, as when the service fails)
typedef TInt TAlarmId;
const TAlarmId KNullAlarmId = 0;
const TUid KASCliCategoryClock = { 0x101F5030 };
enum TAlarmCharacteristics { EAlarmCharacteristicsSessionSpecific = 0, EAlarmCharacteristicsDoNotNotifyAlarmAlertServer = 1, EAlarmCharacteristicsIsFixed = 2, EAlarmCharacteristicsDeQueueIfDueTimeInPast = 3 };
enum TAlarmRepeatDefinition { EAlarmRepeatDefintionRepeatOnce = 0, EAlarmRepeatDefintionRepeatNext24Hours, EAlarmRepeatDefintionRepeatDaily, EAlarmRepeatDefintionRepeatWorkday, EAlarmRepeatDefintionRepeatWeekly };
enum TAlarmStatus { EAlarmStatusEnabled = 0, EAlarmStatusDisabled };
enum TAlarmState { EAlarmStateInPreparation = -1, EAlarmStateQueued = 0, EAlarmStateSnoozed, EAlarmStateWaitingToNotify, EAlarmStateNotifying, EAlarmStateNotified };
enum TAlarmChangeEvent { EAlarmChangeEventUndefined = 0, EAlarmChangeEventState, EAlarmChangeEventStatus, EAlarmChangeEventCharacteristics, EAlarmChangeEventAlarmDeletion, EAlarmChangeEventAlarmAddition, EAlarmChangeEventTimerExpired, EAlarmChangeEventSoundPlaying, EAlarmChangeEventSoundStopped, EAlarmChangeEventPlayIntervalsChanged, EAlarmChangeEventGlobalSoundStateChanged, EAlarmChangeEventHeadQueueItemChanged, EAlarmChangeEventSystemDateTimeChanged = 12, EAlarmChangeEventAlarmUIVisible, EAlarmChangeEventAlarmUIInvisible, EAlarmChangeEventAlarmData, EAlarmChangeEventRestoreStarted, EAlarmChangeEventRestoreCompleted, EAlarmChangeEventRestoreFailed };
class TBitFlags { public: TBitFlags() : i(0) {} void Set(TInt b) { i |= 1 << b; } void Clear(TInt b) { i &= ~(1 << b); } TBool IsSet(TInt b) const { return (i >> b) & 1; } TInt i; };
class TASShdAlarm { public: TASShdAlarm() : iId(0), iRep(EAlarmRepeatDefintionRepeatOnce) {} TAlarmId Id() const { return iId; } TUid& Category() { return iCat; } TDes& Message() { return iMsg; } TTime& NextDueTime() { return iDue; } TTime& OriginalExpiryTime() { return iDue; } TAlarmRepeatDefinition& RepeatDefinition() { return iRep; } TBitFlags& ClientFlags() { return iFlags; } TBitFlags& Characteristics() { return iChar; } TInt& ClientData1() { return iData1; }
  TAlarmStatus Status() const { return EAlarmStatusEnabled; } TAlarmState State() const { return EAlarmStateQueued; } TDes& SoundName() { return iSound; } TAlarmId iId; TUid iCat; TBuf<128> iMsg; TBuf<32> iSound; TTime iDue; TAlarmRepeatDefinition iRep; TBitFlags iFlags; TBitFlags iChar; TInt iData1; };
class RASCliSession : public RHandleBase { public: TInt Connect() { return KErrNone; } TInt AlarmAdd(TASShdAlarm& a) { static TInt n = 100; a.iId = ++n; return KErrNone; } TInt AlarmDelete(TAlarmId) { return KErrNone; } TInt GetAlarmDetails(TAlarmId, TASShdAlarm&) const { return KErrNone; } void NotifyChange(TRequestStatus&, TAlarmId&) {} void NotifyChangeCancel() {} TInt GetAlarmIdListL(RArray<TAlarmId>&) const { return 0; } };
class MMdaAudioPlayerCallback { public: virtual void MapcInitComplete(TInt, const TTimeIntervalMicroSeconds&) = 0; virtual void MapcPlayComplete(TInt) = 0; };
enum { KMdaRepeatForever = -2 };
class CMdaAudioPlayerUtility : public CBase {};
class MMdaAudioToneObserver { public: virtual void MatoPrepareComplete(TInt) = 0; virtual void MatoPlayComplete(TInt) = 0; };
class CMdaAudioToneUtility : public CBase {};
class CHWRMVibra : public CBase {};
#endif
