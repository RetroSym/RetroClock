// hsym: a small host emulation of the Symbian APIs RetroClock's UI uses, so the real
// screen code can be drawn on a PC (tests/preview). Not a Symbian implementation: only
// what the UI needs, with the same meaning.
#ifndef HSYM_H
#define HSYM_H
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
typedef int TInt; typedef unsigned int TUint; typedef int TBool; typedef long long TInt64;
typedef unsigned char TUint8; typedef unsigned short TUint16; typedef unsigned int TUint32; typedef signed char TInt8;
typedef short TInt16; typedef int TInt32; typedef double TReal; typedef void TAny; typedef unsigned short TText;
typedef unsigned long long TUint64;
enum { EFalse = 0, ETrue = 1 };
#define KErrNone 0
#define KErrNotFound (-1)
#define KErrGeneral (-2)
#define KErrCancel (-3)
#define KErrNoMemory (-4)
#define KErrNotSupported (-5)
#define KErrArgument (-6)
#define KErrOverflow (-9)
#define KErrUnderflow (-10)
#define KErrAlreadyExists (-11)
#define KErrPathNotFound (-12)
#define KErrDied (-13)
#define KErrInUse (-14)
#define KErrNotReady (-18)
#define KErrEof (-25)
#define KErrTimedOut (-33)
#define KErrPermissionDenied (-46)
#define IMPORT_C
#define EXPORT_C
#define LOCAL_C static
#define GLDEF_C
#define GLREF_C extern
#define TRAPD(e, s) TInt e = 0; { s; }
#define TRAP(e, s) { e = 0; s; }
#define TRAP_IGNORE(s) { s; }
#define __ASSERT_DEBUG(a,b)
#define __ASSERT_ALWAYS(a,b)
#define ASSERT(a)
#define NONSHARABLE_CLASS(x) class x
#define VA_LIST va_list
#define VA_START(a,b) va_start(a,b)
#define VA_END(a) va_end(a)
template <class T> inline T Max(T a, T b) { return a > b ? a : b; }
template <class T> inline T Min(T a, T b) { return a < b ? a : b; }
template <class T> inline T Abs(T a) { return a < 0 ? -a : a; }
inline TInt Max(TInt a, TInt b) { return a > b ? a : b; }
inline TInt Min(TInt a, TInt b) { return a < b ? a : b; }
struct TLeave {}; extern TLeave ELeave;
inline void* operator new(size_t n, TLeave) { void* p = calloc(1, n); return p; }
inline void* operator new[](size_t n, TLeave) { return calloc(1, n); }
class Mem { public: static void Copy(TAny* d, const TAny* s, TInt n) { memmove(d, s, n); } static void FillZ(TAny* d, TInt n) { memset(d, 0, n); } static void Fill(TAny* d, TInt n, TInt c) { memset(d, c, n); } };
class TUid { public: TInt iUid; static TUid Uid(TInt a) { TUid u; u.iUid = a; return u; } TBool operator==(const TUid& o) const { return iUid == o.iUid; } TBool operator!=(const TUid& o) const { return iUid != o.iUid; } };
class TChar { public: TChar(TUint c) : i(c) {} operator TUint() const { return i; } TUint i;
  TBool IsDigit() const { return i >= '0' && i <= '9'; } TBool IsSpace() const { return i == ' ' || i == '\t' || i == '\n' || i == '\r'; }
  TChar GetUpperCase() const { return (i >= 'a' && i <= 'z') ? i - 32 : i; } TChar GetLowerCase() const { return (i >= 'A' && i <= 'Z') ? i + 32 : i; } };

// ---------------- descriptors
template <class T> class TRefByValue { public: TRefByValue(T& a) : iRef(a) {} operator T&() const { return iRef; } private: T& iRef; };
class TPtrC8; class TPtrC16; class HBufC16; class TDesC16;
class TDesC8 { public: TDesC8() : iLength(0), iPtr(0) {} TInt Length() const { return iLength; } const TUint8* Ptr() const { return iPtr; } TUint8 operator[](TInt i) const { return iPtr[i]; }
  TInt Compare(const TDesC8& o) const; TInt Find(const TDesC8& o) const; TPtrC8 Left(TInt) const; TPtrC8 Mid(TInt) const; TPtrC8 Mid(TInt, TInt) const; TPtrC8 Right(TInt) const; TInt Locate(TChar c) const;
  protected: TInt iLength; TUint8* iPtr; };
class TDes8Overflow { public: virtual void Overflow(class TDes8&) = 0; virtual ~TDes8Overflow() {} };
class TDes8 : public TDesC8 { public: TDes8() : iMax(0) {} TInt MaxLength() const { return iMax; } void Copy(const TDesC8&); void Copy(const TDesC16&); void Copy(const TUint8*, TInt); void Append(const TDesC8&); void Append(TChar);
  void Append(const TUint8*, TInt); void SetLength(TInt n) { iLength = n; } void Zero() { iLength = 0; } void Format(TRefByValue<const TDesC8> aFmt, ...); void AppendFormatList(const TDesC8&, va_list, TDes8Overflow* = 0);
  TUint8* Ptr() { return iPtr; } const TUint8* Ptr() const { return iPtr; } void FillZ(TInt n) { memset(iPtr, 0, n); iLength = n; } void SetMax() { iLength = iMax; } TUint8& operator[](TInt i) { return iPtr[i]; } TUint8 operator[](TInt i) const { return iPtr[i]; }
  TDes8& operator=(const TDesC8& o) { Copy(o); return *this; } const TUint8* PtrZ() { if (iLength < iMax) iPtr[iLength] = 0; return iPtr; } void ZeroTerminate() { PtrZ(); } void AppendNum(TInt);
  protected: TInt iMax; };
class TPtrC8 : public TDesC8 { public: TPtrC8() {} TPtrC8(const TDesC8& d) { Set(d); } TPtrC8(const TUint8* p, TInt n) { Set(p, n); } TPtrC8(const TUint8* p) { Set(p, strlen((const char*)p)); }
  void Set(const TDesC8& d) { iPtr = (TUint8*)d.Ptr(); iLength = d.Length(); } void Set(const TUint8* p, TInt n) { iPtr = (TUint8*)p; iLength = n; } };
class TPtr8 : public TDes8 { public: TPtr8(TUint8* p, TInt m) { iPtr = p; iLength = 0; iMax = m; } TPtr8(TUint8* p, TInt l, TInt m) { iPtr = p; iLength = l; iMax = m; } void Set(TUint8* p, TInt l, TInt m) { iPtr = p; iLength = l; iMax = m; }
  TPtr8& operator=(const TDesC8& o) { Copy(o); return *this; } };
template <TInt S> class TBuf8 : public TDes8 { public: TBuf8() { iPtr = iBuf; iMax = S; } TBuf8(const TDesC8& d) { iPtr = iBuf; iMax = S; Copy(d); } TBuf8(const TBuf8& o) { iPtr = iBuf; iMax = S; Copy(o); }
  TBuf8& operator=(const TDesC8& d) { Copy(d); return *this; } TBuf8& operator=(const TBuf8& d) { Copy(d); return *this; } private: TUint8 iBuf[S + 1]; };
class HBufC8 : public TDesC8 { public: static HBufC8* NewL(TInt n); static HBufC8* NewLC(TInt n) { return NewL(n); } static HBufC8* New(TInt n) { return NewL(n); } TPtr8 Des() { return TPtr8(iPtr, iLength, iMax); } private: TInt iMax; };

class TDesC16 { public: TDesC16() : iLength(0), iPtr(0) {} TInt Length() const { return iLength; } const TUint16* Ptr() const { return iPtr; } TUint16 operator[](TInt i) const { return iPtr[i]; }
  TInt Compare(const TDesC16& o) const; TInt CompareF(const TDesC16& o) const; TInt Find(const TDesC16& o) const; TInt FindF(const TDesC16& o) const;
  TPtrC16 Left(TInt) const; TPtrC16 Mid(TInt) const; TPtrC16 Mid(TInt, TInt) const; TPtrC16 Right(TInt) const; TInt Locate(TChar c) const; TInt LocateReverse(TChar c) const;
  HBufC16* AllocL() const; HBufC16* AllocLC() const { return AllocL(); } TBool operator==(const TDesC16& o) const { return Compare(o) == 0; } TBool operator!=(const TDesC16& o) const { return Compare(o) != 0; }
  protected: TInt iLength; TUint16* iPtr; };
class TDes16Overflow { public: virtual void Overflow(class TDes16&) = 0; virtual ~TDes16Overflow() {} };
class TDes16 : public TDesC16 { public: TDes16() : iMax(0) {} TInt MaxLength() const { return iMax; } void Copy(const TDesC16&); void Copy(const TDesC8&); void Copy(const TUint16*, TInt); void Append(const TDesC16&); void Append(TChar); void Append(const TUint16*, TInt);
  void SetLength(TInt n) { iLength = n; } void Zero() { iLength = 0; } void Format(TRefByValue<const TDesC16> aFmt, ...); void AppendFormat(TRefByValue<const TDesC16> aFmt, ...); void AppendFormatList(const TDesC16&, va_list, TDes16Overflow* = 0);
  void AppendNum(TInt n); void AppendNum(TInt64 n); void Num(TInt n) { Zero(); AppendNum(n); } void Num(TInt64 n) { Zero(); AppendNum(n); } void Num(TUint, TInt);
  TUint16* Ptr() { return iPtr; } const TUint16* Ptr() const { return iPtr; } void FillZ(TInt n) { memset(iPtr, 0, n * 2); iLength = n; } void SetMax() { iLength = iMax; } void Delete(TInt, TInt); void Insert(TInt, const TDesC16&); void Trim(); void TrimAll(); void TrimRight(); void TrimLeft();
  TUint16& operator[](TInt i) { return iPtr[i]; } TUint16 operator[](TInt i) const { return iPtr[i]; } void LowerCase(); void UpperCase(); void Fill(TChar c, TInt n) { for (TInt i = 0; i < n; i++) iPtr[i] = (TUint16)(TUint)c; iLength = n; } void AppendFill(TChar c, TInt n) { for (TInt i = 0; i < n; i++) Append(c); }
  const TUint16* PtrZ() { if (iLength < iMax) iPtr[iLength] = 0; return iPtr; } TDes16& operator=(const TDesC16& o) { Copy(o); return *this; } TDes16& operator=(const TDes16& o) { Copy(o); return *this; }
  protected: TInt iMax; };
class TPtrC16 : public TDesC16 { public: TPtrC16() {} TPtrC16(const TDesC16& d) { Set(d); } TPtrC16(const TPtrC16& d) : TDesC16() { Set(d); } TPtrC16(const TUint16* p, TInt n) { Set(p, n); } TPtrC16(const TUint16* p) { TInt n = 0; while (p[n]) n++; Set(p, n); }
  TPtrC16(const wchar_t* p) { TInt n = 0; while (p[n]) n++; Set((const TUint16*)p, n); }
  TPtrC16& operator=(const TPtrC16& d) { Set(d); return *this; }
  void Set(const TDesC16& d) { iPtr = (TUint16*)d.Ptr(); iLength = d.Length(); } void Set(const TUint16* p, TInt n) { iPtr = (TUint16*)p; iLength = n; } };
class TPtr16 : public TDes16 { public: TPtr16(TUint16* p, TInt m) { iPtr = p; iLength = 0; iMax = m; } TPtr16(TUint16* p, TInt l, TInt m) { iPtr = p; iLength = l; iMax = m; } void Set(TUint16* p, TInt l, TInt m) { iPtr = p; iLength = l; iMax = m; }
  TPtr16& operator=(const TDesC16& o) { Copy(o); return *this; } };
template <TInt S> class TBuf16 : public TDes16 { public: TBuf16() { iPtr = iBuf; iMax = S; } TBuf16(const TDesC16& d) { iPtr = iBuf; iMax = S; Copy(d); } TBuf16(const TBuf16& o) : TDes16() { iPtr = iBuf; iMax = S; Copy(o); }
  TBuf16& operator=(const TDesC16& d) { Copy(d); return *this; } TBuf16& operator=(const TBuf16& d) { Copy(d); return *this; } private: TUint16 iBuf[S + 1]; };
class HBufC16 : public TDesC16 { public: static HBufC16* NewL(TInt n); static HBufC16* NewLC(TInt n) { return NewL(n); } static HBufC16* New(TInt n) { return NewL(n); } TPtr16 Des() { return TPtr16(iPtr, iLength, iMax); } HBufC16* ReAllocL(TInt n);
  void operator delete(void* p) { free(p); } private: TInt iMax; };
typedef TDesC16 TDesC; typedef TDes16 TDes; typedef TPtrC16 TPtrC; typedef TPtr16 TPtr; typedef HBufC16 HBufC;
template <TInt S> class TBuf : public TBuf16<S> { public: TBuf() {} TBuf(const TDesC16& d) : TBuf16<S>(d) {} TBuf(const TBuf& d) : TBuf16<S>(d) {} TBuf& operator=(const TDesC16& d) { this->Copy(d); return *this; } TBuf& operator=(const TBuf& d) { this->Copy(d); return *this; } };
template <TInt S> class TLitC { public: TLitC(const wchar_t* s) : iDes((const TUint16*)s, S - 1) {} operator TRefByValue<const TDesC16>() const { return TRefByValue<const TDesC16>(iDes); } operator const TDesC&() const { return iDes; } const TDesC& operator()() const { return iDes; } const TDesC* operator&() const { return &iDes; } TPtrC16 iDes; };
template <TInt S> class TLitC8 { public: TLitC8(const char* s) : iDes((const TUint8*)s, S - 1) {} operator const TDesC8&() const { return iDes; } const TDesC8& operator()() const { return iDes; } const TDesC8* operator&() const { return &iDes; } TPtrC8 iDes; };
#define _LIT(n, s) static const TLitC<sizeof(L##s)/2> n(L##s)
#define _LIT8(n, s) static const TLitC8<sizeof(s)> n(s)
#define _L(s) TPtrC16((const wchar_t*)L##s)
#define _L8(s) TPtrC8((const TUint8*)s)
const TInt KMaxFileName = 256;
class TFileName : public TBuf<256> {};

class User { public: static void Leave(TInt); static void LeaveIfError(TInt e) { if (e < 0) Leave(e); } static void LeaveNoMemory() { Leave(KErrNoMemory); } static TInt StringLength(const TUint8* s) { return strlen((const char*)s); } static TInt StringLength(const TUint16* s) { TInt n = 0; while (s[n]) n++; return n; } static void After(TInt) {}
  static void ResetInactivityTime() {} static TUint TickCount(); static TUint32 FastCounter(); static void Panic(const TDesC&, TInt); static TInt InfoPrint(const TDesC&) { return 0; } static TAny* Alloc(TInt n) { return malloc(n); } static void Free(TAny* p) { free(p); } static void Exit(TInt c) { exit(c); } };
class CBase { public: virtual ~CBase() {} static void* operator new(size_t n) { return calloc(1, n); } static void* operator new(size_t n, TLeave) { return calloc(1, n); } static void operator delete(void* p) { free(p); } };
class CleanupStack { public: static void PushL(TAny*) {} static void PushL(CBase*) {} static void Pop() {} static void Pop(TAny*) {} static void PopAndDestroy() {} static void PopAndDestroy(TAny*) {} static void PopAndDestroy(TInt) {} };
template <class T> void CleanupClosePushL(T&) {}
class TRequestStatus { public: TRequestStatus() : i(0) {} TRequestStatus(TInt a) : i(a) {} operator TInt() const { return i; } TInt Int() const { return i; } TBool operator==(TInt a) const { return i == a; } TBool operator!=(TInt a) const { return i != a; } TRequestStatus& operator=(TInt a) { i = a; return *this; } TInt i; };
class CActive : public CBase { public: enum TPriority { EPriorityIdle = -100, EPriorityLow = -20, EPriorityStandard = 0, EPriorityUserInput = 10, EPriorityHigh = 20 };
  CActive(TInt) : iActive(EFalse) {} void Cancel() { if (iActive) { DoCancel(); iActive = EFalse; } } TBool IsActive() const { return iActive; } void SetActive() { iActive = ETrue; } void Deque() {} virtual void RunL() = 0; virtual void DoCancel() = 0; virtual TInt RunError(TInt) { return 0; } void SetPriority(TInt) {}
  protected: TRequestStatus iStatus; TBool iActive; };
class CActiveScheduler { public: static void Add(CActive*) {} };
class TCallBack { public: TCallBack() : iFunction(0), iPtr(0) {} TCallBack(TInt (*f)(TAny*), TAny* p) : iFunction(f), iPtr(p) {} TInt CallBack() const { return iFunction ? iFunction(iPtr) : 0; } TInt (*iFunction)(TAny*); TAny* iPtr; };
class CPeriodic : public CActive { public: CPeriodic() : CActive(0) {} static CPeriodic* NewL(TInt) { return new CPeriodic; } void Start(TInt, TInt, TCallBack c) { iCb = c; SetActive(); } void RunL() {} void DoCancel() {} TCallBack iCb; };
class CAsyncCallBack : public CActive { public: CAsyncCallBack(const TCallBack& c, TInt) : CActive(0), iCb(c) {} void CallBack() { SetActive(); } void RunL() {} void DoCancel() {} TCallBack iCb; };
class TFullName : public TBuf<256> {};
class TFindProcess { public: TFindProcess(const TDesC&) {} TInt Next(TFullName&) { return KErrNotFound; } };
class CIdle : public CActive { public: CIdle() : CActive(0) {} static CIdle* NewL(TInt) { return new CIdle; } void Start(TCallBack c) { iCb = c; SetActive(); } void RunL() {} void DoCancel() {} TCallBack iCb; };
class RHandleBase { public: RHandleBase() : iHandle(0) {} void Close() {} TInt Handle() const { return iHandle; } protected: TInt iHandle; };
class RProcess : public RHandleBase { public: TInt Create(const TDesC&, const TDesC&) { return KErrNotSupported; } void Resume() {} };
static const TPtrC16 KNullDesC((const wchar_t*)L"");
class TTimeIntervalMicroSeconds32 { public: TTimeIntervalMicroSeconds32(TInt a) : i(a) {} TInt Int() const { return i; } TInt i; };
class RTimer : public RHandleBase { public: TInt CreateLocal() { return 0; } void After(TRequestStatus&, TTimeIntervalMicroSeconds32) {} void HighRes(TRequestStatus&, TTimeIntervalMicroSeconds32) {} void Cancel() {} void At(TRequestStatus&, const class TTime&) {} };
class RAllocator {};
class RThread : public RHandleBase { public: TInt Create(const TDesC&, TInt(*)(TAny*), TInt, TAny*, TAny*, TInt) { return KErrNotSupported; } TInt Create(const TDesC&, TInt(*)(TAny*), TInt, RAllocator*, TAny*) { return KErrNotSupported; } void Resume() {} void Kill(TInt) {} void SetPriority(TInt) {} void Logon(TRequestStatus&) {} };
enum TThreadPriority { EPriorityNormal = 0, EPriorityMore, EPriorityLess, EPriorityAbsoluteLow };
class RMutex : public RHandleBase { public: TInt CreateLocal() { return 0; } void Wait() {} void Signal() {} };
class TTimeIntervalMicroSeconds { public: TTimeIntervalMicroSeconds() : i(0) {} TTimeIntervalMicroSeconds(TInt64 a) : i(a) {} TInt64 Int64() const { return i; } TInt64 i; };
class TTimeIntervalSeconds { public: TTimeIntervalSeconds() : i(0) {} TTimeIntervalSeconds(TInt a) : i(a) {} TInt Int() const { return i; } TInt i; };
class TTimeIntervalMinutes { public: TTimeIntervalMinutes(TInt a) : i(a) {} TInt Int() const { return i; } TInt i; };
enum TMonth { EJanuary = 0, EFebruary, EMarch, EApril, EMay, EJune, EJuly, EAugust, ESeptember, EOctober, ENovember, EDecember };
class TDateTime { public: TDateTime() : y(1970), mo(0), d(0), h(0), mi(0), s(0), us(0) {} TDateTime(TInt a, TInt b, TInt c, TInt dd, TInt e, TInt f, TInt g) : y(a), mo(b), d(c), h(dd), mi(e), s(f), us(g) {}
  TInt Year() const { return y; } TInt Month() const { return mo; } TInt Day() const { return d; } TInt Hour() const { return h; } TInt Minute() const { return mi; } TInt Second() const { return s; } TInt MicroSecond() const { return us; } TInt y, mo, d, h, mi, s, us; };
// host TTime: microseconds since 1970-01-01 00:00 (the app only uses differences and its own epoch)
class TTime { public: TTime() : i(0) {} TTime(TInt64 a) : i(a) {} TTime(const TDateTime& d); void HomeTime(); void UniversalTime(); TInt64 Int64() const { return i; } TDateTime DateTime() const; TTime& operator=(TInt64 a) { i = a; return *this; }
  TTime operator+(const TTimeIntervalMicroSeconds& a) const { return TTime(i + a.i); } TTime operator+(const TTimeIntervalSeconds& a) const { return TTime(i + (TInt64)a.i * 1000000); } TTime operator-(const TTimeIntervalSeconds& a) const { return TTime(i - (TInt64)a.i * 1000000); }
  TTime& operator+=(const TTimeIntervalSeconds& a) { i += (TInt64)a.i * 1000000; return *this; } TTimeIntervalMicroSeconds MicroSecondsFrom(const TTime& o) const { return TTimeIntervalMicroSeconds(i - o.i); }
  TInt SecondsFrom(const TTime& o, TTimeIntervalSeconds& r) const { r = TTimeIntervalSeconds((TInt)((i - o.i) / 1000000)); return 0; } TBool operator<(const TTime& o) const { return i < o.i; } TBool operator>(const TTime& o) const { return i > o.i; } TBool operator==(const TTime& o) const { return i == o.i; }
  TBool operator!=(const TTime& o) const { return i != o.i; } TBool operator<=(const TTime& o) const { return i <= o.i; } TBool operator>=(const TTime& o) const { return i >= o.i; } TInt DayNoInWeek() const; TInt64 i; };
enum TTimeFormat { ETime12 = 0, ETime24 = 1 };
extern TInt gHostStartOfWeek;
class TLocale { public: TLocale() {} TInt StartOfWeek() const { return gHostStartOfWeek; } TTimeFormat TimeFormat() const; TTimeIntervalSeconds UniversalTimeOffset() const; void Refresh() {} };
extern TInt gHostTimeFormat; extern TInt64 gHostNowUtcUs; extern TInt gHostUtcOffsetS;
template <class T> class RArray { public: RArray() : iN(0), iCap(0), iP(0) {} RArray(TInt) : iN(0), iCap(0), iP(0) {} TInt Append(const T& a) { if (iN == iCap) { iCap = iCap ? iCap * 2 : 8; iP = (T*)realloc(iP, iCap * sizeof(T)); } iP[iN++] = a; return 0; } void AppendL(const T& a) { Append(a); }
  TInt Insert(const T& a, TInt k) { Append(a); for (TInt j = iN - 1; j > k; j--) iP[j] = iP[j - 1]; iP[k] = a; return 0; } void Remove(TInt k) { for (TInt j = k; j < iN - 1; j++) iP[j] = iP[j + 1]; iN--; } TInt Count() const { return iN; } T& operator[](TInt k) { return iP[k]; } const T& operator[](TInt k) const { return iP[k]; }
  void Reset() { free(iP); iP = 0; iN = iCap = 0; } void Close() { Reset(); } TInt Find(const T& a) const { for (TInt j = 0; j < iN; j++) if (memcmp(&iP[j], &a, sizeof(T)) == 0) return j; return KErrNotFound; } private: TInt iN, iCap; T* iP; };
template <class T> class RPointerArray { public: RPointerArray() {} TInt Append(const T* a) { return iA.Append((T*)a); } void AppendL(const T* a) { Append(a); } void Remove(TInt k) { iA.Remove(k); } TInt Count() const { return iA.Count(); } T*& operator[](TInt k) { return iA[k]; } T* const& operator[](TInt k) const { return iA[k]; }
  void Reset() { iA.Reset(); } void ResetAndDestroy() { for (TInt k = 0; k < iA.Count(); k++) delete iA[k]; iA.Reset(); } void Close() { iA.Close(); } TInt Find(const T* a) const { for (TInt k = 0; k < iA.Count(); k++) if (iA[k] == a) return k; return KErrNotFound; } TInt Insert(const T* a, TInt k) { return iA.Insert((T*)a, k); } private: RArray<T*> iA; };
class Math { public: static TInt Sin(TReal& r, const TReal& a) { r = sin(a); return 0; } static TInt Cos(TReal& r, const TReal& a) { r = cos(a); return 0; } static TInt ATan(TReal& r, const TReal& a) { r = atan(a); return 0; } static TInt ATan(TReal& r, const TReal& y, const TReal& x) { r = atan2(y, x); return 0; }
  static TInt Sqrt(TReal& r, const TReal& a) { r = sqrt(a); return 0; } static TInt Round(TReal& r, const TReal& a, TInt d) { TReal m = pow(10.0, d); r = floor(a * m + 0.5) / m; return 0; } static TInt Int(TInt32& r, const TReal& a) { r = (TInt32)a; return 0; } static TReal Pi() { return M_PI; }
  static TInt Exp(TReal& r, const TReal& a) { r = exp(a); return 0; } static TInt Pow(TReal& r, const TReal& a, const TReal& b) { r = pow(a, b); return 0; } };
const TReal KPi = 3.14159265358979323846;
class TPoint { public: TPoint() : iX(0), iY(0) {} TPoint(TInt x, TInt y) : iX(x), iY(y) {} TInt iX, iY; TPoint operator+(const TPoint& o) const { return TPoint(iX + o.iX, iY + o.iY); } TPoint operator-(const TPoint& o) const { return TPoint(iX - o.iX, iY - o.iY); }
  TBool operator==(const TPoint& o) const { return iX == o.iX && iY == o.iY; } TBool operator!=(const TPoint& o) const { return !(*this == o); } TPoint& operator+=(const TPoint& o) { iX += o.iX; iY += o.iY; return *this; } TPoint& operator-=(const TPoint& o) { iX -= o.iX; iY -= o.iY; return *this; } };
class TSize { public: TSize() : iWidth(0), iHeight(0) {} TSize(TInt w, TInt h) : iWidth(w), iHeight(h) {} TInt iWidth, iHeight; TBool operator==(const TSize& o) const { return iWidth == o.iWidth && iHeight == o.iHeight; } TBool operator!=(const TSize& o) const { return !(*this == o); } };
class TRect { public: TRect() {} TRect(TInt a, TInt b, TInt c, TInt d) : iTl(a, b), iBr(c, d) {} TRect(const TPoint& a, const TPoint& b) : iTl(a), iBr(b) {} TRect(const TPoint& a, const TSize& s) : iTl(a), iBr(a.iX + s.iWidth, a.iY + s.iHeight) {} TRect(const TSize& s) : iTl(0, 0), iBr(s.iWidth, s.iHeight) {}
  TPoint iTl, iBr; TInt Width() const { return iBr.iX - iTl.iX; } TInt Height() const { return iBr.iY - iTl.iY; } TSize Size() const { return TSize(Width(), Height()); } TPoint Center() const { return TPoint((iTl.iX + iBr.iX) / 2, (iTl.iY + iBr.iY) / 2); }
  TBool Contains(const TPoint& p) const { return p.iX >= iTl.iX && p.iX < iBr.iX && p.iY >= iTl.iY && p.iY < iBr.iY; } void SetRect(TInt a, TInt b, TInt c, TInt d) { *this = TRect(a, b, c, d); } void SetRect(const TPoint& a, const TSize& s) { *this = TRect(a, s); }
  void Grow(TInt x, TInt y) { iTl.iX -= x; iTl.iY -= y; iBr.iX += x; iBr.iY += y; } void Shrink(TInt x, TInt y) { Grow(-x, -y); } void Move(TInt x, TInt y) { iTl.iX += x; iBr.iX += x; iTl.iY += y; iBr.iY += y; } void Move(const TPoint& p) { Move(p.iX, p.iY); }
  TBool IsEmpty() const { return Width() <= 0 || Height() <= 0; } TBool Intersects(const TRect& o) const { return !(o.iBr.iX <= iTl.iX || o.iTl.iX >= iBr.iX || o.iBr.iY <= iTl.iY || o.iTl.iY >= iBr.iY); }
  void Intersection(const TRect& o) { iTl.iX = Max(iTl.iX, o.iTl.iX); iTl.iY = Max(iTl.iY, o.iTl.iY); iBr.iX = Min(iBr.iX, o.iBr.iX); iBr.iY = Min(iBr.iY, o.iBr.iY); }
  void BoundingRect(const TRect& o) { iTl.iX = Min(iTl.iX, o.iTl.iX); iTl.iY = Min(iTl.iY, o.iTl.iY); iBr.iX = Max(iBr.iX, o.iBr.iX); iBr.iY = Max(iBr.iY, o.iBr.iY); } };
class TRgb { public: TRgb() : v(0) {} TRgb(TInt r, TInt g, TInt b) : v((r << 16) | (g << 8) | b) {} TRgb(TUint32 a) : v(a) {} TRgb(TInt r, TInt g, TInt b, TInt) : v((r << 16) | (g << 8) | b) {} TInt Red() const { return (v >> 16) & 255; } TInt Green() const { return (v >> 8) & 255; } TInt Blue() const { return v & 255; } TUint32 v; };
const TRgb KRgbBlack(0,0,0); const TRgb KRgbWhite(255,255,255);
enum TDisplayMode { ENone = 0, EGray2, EGray256 = 5, EColor256 = 7, EColor64K = 11, EColor16M = 12, EColor16MU = 14, EColor16MA = 15 };

// ---------------- files (paths like C:\x\y map to the folder in $PREVIEW_FS)
class TEntry { public: TInt iSize; };
enum TFileMode { EFileRead = 0, EFileShareExclusive = 0, EFileShareReadersOnly = 2, EFileShareReadersOrWriters = 4, EFileShareAny = 8, EFileStreamText = 0x100, EFileWrite = 0x200 };
enum TSeek { ESeekStart, ESeekCurrent, ESeekEnd };
enum TDriveNumber { EDriveC = 2, EDriveE = 4 };
class RFs : public RHandleBase { public: TInt Connect() { return 0; } TInt MkDirAll(const TDesC&); TInt Delete(const TDesC&); TInt Rename(const TDesC&, const TDesC&); TInt PrivatePath(TDes& a) { a.Copy(_L("\\private\\E7A3D5E1\\")); return 0; } TInt Replace(const TDesC&, const TDesC&); TInt Entry(const TDesC&, TEntry&); TInt CreatePrivatePath(TInt) { return 0; } };
class RFile : public RHandleBase { public: RFile() : iF(0) {} TInt Open(RFs&, const TDesC&, TUint); TInt Replace(RFs&, const TDesC&, TUint); TInt Create(RFs&, const TDesC&, TUint); TInt Read(TDes8&); TInt Read(TDes8& d, TInt) { return Read(d); } TInt Write(const TDesC8&); TInt Size(TInt&) const; TInt SetSize(TInt); TInt Seek(TSeek, TInt&) const; TInt Flush(); void Close(); void* iF; };
class BaflUtils { public: static TBool FileExists(const RFs&, const TDesC&); static TInt EnsurePathExistsL(RFs& f, const TDesC& p) { return f.MkDirAll(p); } };
class CnvUtfConverter { public: static TInt ConvertToUnicodeFromUtf8(TDes16&, const TDesC8&); static TInt ConvertFromUnicodeToUtf8(TDes8&, const TDesC16&); };
class HAL { public: enum TAttribute { EFastCounterFrequency, ENanoTickPeriod, EMachineUid }; static TInt Get(TAttribute a, TInt& v) { v = a == EFastCounterFrequency ? 1000000 : 1000; return 0; } };
#endif
