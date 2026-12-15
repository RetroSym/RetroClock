// host_impl: bodies for hsym.h / hgfx.h (see those). FreeType draws the text.
#include "hgfx.h"
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>
#include <errno.h>
#include <string>
#include <ft2build.h>
#include FT_FREETYPE_H

TLeave ELeave;
TInt gHostTimeFormat = 0;            // 12-hour like the user's phone
TInt64 gHostNowUtcUs = 0;
TInt gHostStartOfWeek = 0;
TInt gHostUtcOffsetS = 19800;        // Asia/Calcutta

struct HostLeave { TInt e; };
void User::Leave(TInt e) { fprintf(stderr, "Leave %d\n", e); throw HostLeave(); }
TUint User::TickCount() { return (TUint)(gHostNowUtcUs / 15625); }
TUint32 User::FastCounter() { return (TUint32)gHostNowUtcUs; }
void User::Panic(const TDesC&, TInt c) { fprintf(stderr, "panic %d\n", c); abort(); }

// ---- 8-bit descriptors
TInt TDesC8::Compare(const TDesC8& o) const { TInt n = Min(iLength, o.iLength); TInt r = memcmp(iPtr, o.iPtr, n); return r ? r : iLength - o.iLength; }
TInt TDesC8::Find(const TDesC8& o) const { if (!o.iLength) return 0; for (TInt i = 0; i + o.iLength <= iLength; i++) if (!memcmp(iPtr + i, o.iPtr, o.iLength)) return i; return KErrNotFound; }
TPtrC8 TDesC8::Left(TInt n) const { return TPtrC8(iPtr, Min(n, iLength)); }
TPtrC8 TDesC8::Mid(TInt p) const { return TPtrC8(iPtr + p, iLength - p); }
TPtrC8 TDesC8::Mid(TInt p, TInt n) const { return TPtrC8(iPtr + p, n); }
TPtrC8 TDesC8::Right(TInt n) const { n = Min(n, iLength); return TPtrC8(iPtr + iLength - n, n); }
TInt TDesC8::Locate(TChar c) const { for (TInt i = 0; i < iLength; i++) if (iPtr[i] == (TUint)c) return i; return KErrNotFound; }
void TDes8::Copy(const TDesC8& d) { iLength = Min(d.Length(), iMax); memmove(iPtr, d.Ptr(), iLength); }
void TDes8::Copy(const TDesC16& d) { iLength = Min(d.Length(), iMax); for (TInt i = 0; i < iLength; i++) iPtr[i] = (TUint8)d[i]; }
void TDes8::Copy(const TUint8* p, TInt n) { iLength = Min(n, iMax); memmove(iPtr, p, iLength); }
void TDes8::Append(const TDesC8& d) { Append(d.Ptr(), d.Length()); }
void TDes8::Append(TChar c) { if (iLength < iMax) iPtr[iLength++] = (TUint8)(TUint)c; }
void TDes8::Append(const TUint8* p, TInt n) { n = Min(n, iMax - iLength); memmove(iPtr + iLength, p, n); iLength += n; }
void TDes8::AppendNum(TInt n) { char b[24]; sprintf(b, "%d", n); Append((const TUint8*)b, strlen(b)); }
// a tiny Symbian-format reader: %d %i %u %x %c %s %S %Ld %f with flags/width
static void SymFormat(const TUint16* f16, const TUint8* f8, TInt n, va_list ap, std::basic_string<TUint16>& out)
    {
    for (TInt i = 0; i < n; i++)
        {
        TUint c = f16 ? f16[i] : f8[i];
        if (c != '%') { out.push_back((TUint16)c); continue; }
        std::string spec = "%";
        i++;
        while (i < n) { TUint d = f16 ? f16[i] : f8[i]; if (strchr("-+ 0#123456789.", d)) { spec += (char)d; i++; } else break; }
        TBool lng = EFalse;
        if (i < n && (f16 ? f16[i] : f8[i]) == 'L') { lng = ETrue; i++; }
        if (i >= n) break;
        TUint t = f16 ? f16[i] : f8[i];
        char buf[128];
        if (t == '%') { out.push_back('%'); continue; }
        if (t == 'S') { const TDesC16* d = va_arg(ap, const TDesC16*); for (TInt k = 0; k < d->Length(); k++) out.push_back((*d)[k]); continue; }
        if (t == 's') { const char* s = va_arg(ap, const char*); while (*s) out.push_back((TUint8)*s++); continue; }
        if (t == 'c') { out.push_back((TUint16)va_arg(ap, int)); continue; }
        if (t == 'f' || t == 'g') { spec += (char)t; snprintf(buf, sizeof buf, spec.c_str(), va_arg(ap, double)); }
        else if (lng) { spec += "ll"; spec += (char)(t == 'i' ? 'd' : t); snprintf(buf, sizeof buf, spec.c_str(), va_arg(ap, long long)); }
        else { spec += (char)(t == 'i' ? 'd' : t); snprintf(buf, sizeof buf, spec.c_str(), va_arg(ap, int)); }
        for (char* q = buf; *q; q++) out.push_back((TUint8)*q);
        }
    }
void TDes8::Format(TRefByValue<const TDesC8> aFmt, ...) { va_list ap; va_start(ap, aFmt); Zero(); AppendFormatList(aFmt, ap); va_end(ap); }
void TDes8::AppendFormatList(const TDesC8& f, va_list ap, TDes8Overflow*) { std::basic_string<TUint16> o; SymFormat(0, f.Ptr(), f.Length(), ap, o); for (size_t i = 0; i < o.size(); i++) Append(TChar(o[i])); }
HBufC8* HBufC8::NewL(TInt n) { HBufC8* h = (HBufC8*)calloc(1, sizeof(HBufC8) + n + 1); h->iPtr = (TUint8*)(h + 1); h->iLength = 0; h->iMax = n; return h; }

// ---- 16-bit descriptors
static TUint16 Fold(TUint16 c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
TInt TDesC16::Compare(const TDesC16& o) const { TInt n = Min(iLength, o.iLength); for (TInt i = 0; i < n; i++) if (iPtr[i] != o.iPtr[i]) return iPtr[i] - o.iPtr[i]; return iLength - o.iLength; }
TInt TDesC16::CompareF(const TDesC16& o) const { TInt n = Min(iLength, o.iLength); for (TInt i = 0; i < n; i++) if (Fold(iPtr[i]) != Fold(o.iPtr[i])) return Fold(iPtr[i]) - Fold(o.iPtr[i]); return iLength - o.iLength; }
TInt TDesC16::Find(const TDesC16& o) const { if (!o.iLength) return 0; for (TInt i = 0; i + o.iLength <= iLength; i++) if (!memcmp(iPtr + i, o.iPtr, o.iLength * 2)) return i; return KErrNotFound; }
TInt TDesC16::FindF(const TDesC16& o) const { if (!o.iLength) return 0; for (TInt i = 0; i + o.iLength <= iLength; i++) { TInt k = 0; while (k < o.iLength && Fold(iPtr[i + k]) == Fold(o.iPtr[k])) k++; if (k == o.iLength) return i; } return KErrNotFound; }
TPtrC16 TDesC16::Left(TInt n) const { return TPtrC16(iPtr, Min(n, iLength)); }
TPtrC16 TDesC16::Mid(TInt p) const { return TPtrC16(iPtr + p, iLength - p); }
TPtrC16 TDesC16::Mid(TInt p, TInt n) const { return TPtrC16(iPtr + p, n); }
TPtrC16 TDesC16::Right(TInt n) const { n = Min(n, iLength); return TPtrC16(iPtr + iLength - n, n); }
TInt TDesC16::Locate(TChar c) const { for (TInt i = 0; i < iLength; i++) if (iPtr[i] == (TUint)c) return i; return KErrNotFound; }
TInt TDesC16::LocateReverse(TChar c) const { for (TInt i = iLength - 1; i >= 0; i--) if (iPtr[i] == (TUint)c) return i; return KErrNotFound; }
HBufC16* TDesC16::AllocL() const { HBufC16* h = HBufC16::NewL(iLength); memcpy((void*)h->Ptr(), iPtr, iLength * 2); ((TDesC16*)h)->iLength = iLength; return h; }
void TDes16::Copy(const TDesC16& d) { iLength = Min(d.Length(), iMax); memmove(iPtr, d.Ptr(), iLength * 2); }
void TDes16::Copy(const TDesC8& d) { iLength = Min(d.Length(), iMax); for (TInt i = 0; i < iLength; i++) iPtr[i] = d[i]; }
void TDes16::Copy(const TUint16* p, TInt n) { iLength = Min(n, iMax); memmove(iPtr, p, iLength * 2); }
void TDes16::Append(const TDesC16& d) { Append(d.Ptr(), d.Length()); }
void TDes16::Append(TChar c) { if (iLength < iMax) iPtr[iLength++] = (TUint16)(TUint)c; }
void TDes16::Append(const TUint16* p, TInt n) { n = Min(n, iMax - iLength); memmove(iPtr + iLength, p, n * 2); iLength += n; }
void TDes16::AppendFormatList(const TDesC16& f, va_list ap, TDes16Overflow*) { std::basic_string<TUint16> o; SymFormat(f.Ptr(), 0, f.Length(), ap, o); Append(o.data(), o.size()); }
void TDes16::Format(TRefByValue<const TDesC16> aFmt, ...) { va_list ap; va_start(ap, aFmt); Zero(); AppendFormatList(aFmt, ap); va_end(ap); }
void TDes16::AppendFormat(TRefByValue<const TDesC16> aFmt, ...) { va_list ap; va_start(ap, aFmt); AppendFormatList(aFmt, ap); va_end(ap); }
void TDes16::AppendNum(TInt n) { char b[24]; sprintf(b, "%d", n); for (char* q = b; *q; q++) Append(TChar(*q)); }
void TDes16::AppendNum(TInt64 n) { char b[32]; sprintf(b, "%lld", n); for (char* q = b; *q; q++) Append(TChar(*q)); }
void TDes16::Num(TUint n, TInt radix) { char b[40]; if (radix == 16) sprintf(b, "%x", n); else sprintf(b, "%u", n); Zero(); for (char* q = b; *q; q++) Append(TChar(*q)); }
void TDes16::Delete(TInt p, TInt n) { if (p >= iLength) return; n = Min(n, iLength - p); memmove(iPtr + p, iPtr + p + n, (iLength - p - n) * 2); iLength -= n; }
void TDes16::Insert(TInt p, const TDesC16& d) { TInt n = Min(d.Length(), iMax - iLength); memmove(iPtr + p + n, iPtr + p, (iLength - p) * 2); memmove(iPtr + p, d.Ptr(), n * 2); iLength += n; }
void TDes16::TrimLeft() { TInt k = 0; while (k < iLength && TChar(iPtr[k]).IsSpace()) k++; Delete(0, k); }
void TDes16::TrimRight() { while (iLength && TChar(iPtr[iLength - 1]).IsSpace()) iLength--; }
void TDes16::Trim() { TrimLeft(); TrimRight(); }
void TDes16::TrimAll() { Trim(); for (TInt i = 1; i < iLength;) if (TChar(iPtr[i]).IsSpace() && TChar(iPtr[i - 1]).IsSpace()) Delete(i, 1); else i++; }
void TDes16::LowerCase() { for (TInt i = 0; i < iLength; i++) iPtr[i] = Fold(iPtr[i]); }
void TDes16::UpperCase() { for (TInt i = 0; i < iLength; i++) if (iPtr[i] >= 'a' && iPtr[i] <= 'z') iPtr[i] -= 32; }
HBufC16* HBufC16::NewL(TInt n) { HBufC16* h = (HBufC16*)calloc(1, sizeof(HBufC16) + (n + 1) * 2); h->iPtr = (TUint16*)(h + 1); h->iLength = 0; h->iMax = n; return h; }
HBufC16* HBufC16::ReAllocL(TInt n) { HBufC16* h = NewL(n); h->Des().Copy(*this); free(this); return h; }

// ---- time (TTime: us since 1970; "home" = UTC + gHostUtcOffsetS)
TTime::TTime(const TDateTime& d) { struct tm t; memset(&t, 0, sizeof t); t.tm_year = d.y - 1900; t.tm_mon = d.mo; t.tm_mday = d.d + 1; t.tm_hour = d.h; t.tm_min = d.mi; t.tm_sec = d.s; i = (TInt64)timegm(&t) * 1000000 + d.us; }
void TTime::UniversalTime() { i = gHostNowUtcUs; }
void TTime::HomeTime() { i = gHostNowUtcUs + (TInt64)gHostUtcOffsetS * 1000000; }
TDateTime TTime::DateTime() const { time_t s = (time_t)(i / 1000000); struct tm t; gmtime_r(&s, &t); return TDateTime(t.tm_year + 1900, t.tm_mon, t.tm_mday - 1, t.tm_hour, t.tm_min, t.tm_sec, (TInt)(i % 1000000)); }
TInt TTime::DayNoInWeek() const { time_t s = (time_t)(i / 1000000); struct tm t; gmtime_r(&s, &t); return (t.tm_wday + 6) % 7; }   // Monday = 0
TTimeFormat TLocale::TimeFormat() const { return (TTimeFormat)gHostTimeFormat; }
TTimeIntervalSeconds TLocale::UniversalTimeOffset() const { return TTimeIntervalSeconds(gHostUtcOffsetS); }

// ---- files
static std::string HostPath(const TDesC& p)
    {
    const char* root = getenv("PREVIEW_FS"); std::string s = root ? root : "/tmp/preview_fs";
    TInt k = 0;
    if (p.Length() > 1 && p[1] == ':') { s += '/'; s += (char)Fold(p[0]); k = 2; }
    for (; k < p.Length(); k++) s += p[k] == '\\' ? '/' : (char)p[k];
    return s;
    }
TInt RFs::MkDirAll(const TDesC& p) { std::string s = HostPath(p); for (size_t i = 1; i < s.size(); i++) if (s[i] == '/') { mkdir(s.substr(0, i).c_str(), 0755); } return 0; }
TInt RFs::Delete(const TDesC& p) { return remove(HostPath(p).c_str()) == 0 ? 0 : KErrNotFound; }
TInt RFs::Rename(const TDesC& a, const TDesC& b) { return rename(HostPath(a).c_str(), HostPath(b).c_str()) == 0 ? 0 : KErrNotFound; }
TInt RFs::Replace(const TDesC& a, const TDesC& b) { return Rename(a, b); }
TInt RFs::Entry(const TDesC& p, TEntry& e) { struct stat st; if (stat(HostPath(p).c_str(), &st)) return KErrNotFound; e.iSize = st.st_size; return 0; }
TBool BaflUtils::FileExists(const RFs&, const TDesC& p) { struct stat st; return stat(HostPath(p).c_str(), &st) == 0; }
TInt RFile::Open(RFs&, const TDesC& p, TUint m) { iF = fopen(HostPath(p).c_str(), (m & EFileWrite) ? "r+b" : "rb"); return iF ? 0 : KErrNotFound; }
TInt RFile::Replace(RFs& fs, const TDesC& p, TUint) { fs.MkDirAll(p); iF = fopen(HostPath(p).c_str(), "w+b"); return iF ? 0 : KErrPathNotFound; }
TInt RFile::Create(RFs& fs, const TDesC& p, TUint m) { if (BaflUtils::FileExists(fs, p)) return KErrAlreadyExists; return Replace(fs, p, m); }
TInt RFile::Read(TDes8& d) { d.SetLength(fread((void*)d.Ptr(), 1, d.MaxLength(), (FILE*)iF)); return 0; }
TInt RFile::Write(const TDesC8& d) { fwrite(d.Ptr(), 1, d.Length(), (FILE*)iF); return 0; }
TInt RFile::Size(TInt& s) const { long p = ftell((FILE*)iF); fseek((FILE*)iF, 0, SEEK_END); s = ftell((FILE*)iF); fseek((FILE*)iF, p, SEEK_SET); return 0; }
TInt RFile::SetSize(TInt) { return 0; }
TInt RFile::Seek(TSeek m, TInt& p) const { fseek((FILE*)iF, p, m == ESeekStart ? SEEK_SET : m == ESeekCurrent ? SEEK_CUR : SEEK_END); p = ftell((FILE*)iF); return 0; }
TInt RFile::Flush() { fflush((FILE*)iF); return 0; }
void RFile::Close() { if (iF) fclose((FILE*)iF); iF = 0; }

// ---- UTF-8
TInt CnvUtfConverter::ConvertToUnicodeFromUtf8(TDes16& o, const TDesC8& in)
    {
    o.Zero();
    for (TInt i = 0; i < in.Length();)
        {
        TUint c = in[i++];
        if (c >= 0xE0 && i + 1 < in.Length() + 1) { c = ((c & 15) << 12) | ((in[i] & 63) << 6) | (in[i + 1] & 63); i += 2; }
        else if (c >= 0xC0) { c = ((c & 31) << 6) | (in[i] & 63); i++; }
        o.Append(TChar(c));
        }
    return 0;
    }
TInt CnvUtfConverter::ConvertFromUnicodeToUtf8(TDes8& o, const TDesC16& in)
    {
    o.Zero();
    for (TInt i = 0; i < in.Length(); i++)
        {
        TUint c = in[i];
        if (c < 0x80) o.Append(TChar(c));
        else if (c < 0x800) { o.Append(TChar(0xC0 | (c >> 6))); o.Append(TChar(0x80 | (c & 63))); }
        else { o.Append(TChar(0xE0 | (c >> 12))); o.Append(TChar(0x80 | ((c >> 6) & 63))); o.Append(TChar(0x80 | (c & 63))); }
        }
    return 0;
    }

// ---- fonts (FreeType; a font asked for at N px gets N px per em, like the phone's
// GetNearestFontToDesignHeightInPixels)
static FT_Library gFt;
static FT_Face gFace[2];
static FT_Face Face(TBool b)
    {
    if (!gFt) FT_Init_FreeType(&gFt);
    if (!gFace[b])
        {
        const char* n = b ? getenv("PREVIEW_FONT_BOLD") : getenv("PREVIEW_FONT");
        if (!n) n = b ? "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" : "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf";
        if (FT_New_Face(gFt, n, 0, &gFace[b])) { fprintf(stderr, "no font %s\n", n); exit(2); }
        }
    return gFace[b];
    }
CFont::CFont(TInt px, TBool b) : iFace(0), iPx(px < 4 ? 4 : px), iBold(b) {}
CFont::~CFont() {}
static FT_Face Sized(const CFont* f) { FT_Face fc = Face(f->iBold); FT_Set_Pixel_Sizes(fc, 0, f->iPx); return fc; }
TInt CFont::CharWidthInPixels(TChar c) const { FT_Face fc = Sized(this); FT_Load_Char(fc, c, FT_LOAD_DEFAULT); return (fc->glyph->advance.x + 32) >> 6; }
TInt CFont::TextWidthInPixels(const TDesC& t) const { FT_Face fc = Sized(this); TInt w = 0; for (TInt i = 0; i < t.Length(); i++) { FT_Load_Char(fc, t[i], FT_LOAD_DEFAULT); w += fc->glyph->advance.x; } return (w + 32) >> 6; }
TInt CFont::TextCount(const TDesC& t, TInt maxw) const { FT_Face fc = Sized(this); TInt w = 0; for (TInt i = 0; i < t.Length(); i++) { FT_Load_Char(fc, t[i], FT_LOAD_DEFAULT); w += fc->glyph->advance.x; if ((w + 32) >> 6 > maxw) return i; } return t.Length(); }
TInt CFont::AscentInPixels() const { FT_Face fc = Sized(this); return fc->size->metrics.ascender >> 6; }
TInt CFont::DescentInPixels() const { FT_Face fc = Sized(this); return -(fc->size->metrics.descender >> 6); }
TFontSpec CFont::FontSpecInTwips() const { TFontSpec s; s.iHeight = iPx * 15; return s; }

// ---- gc
void CBitmapContext::Blend(TInt x, TInt y, TUint32 c, TInt a)
    {
    x += iOrigin.iX; y += iOrigin.iY;
    if (!iBmp || x < 0 || y < 0 || x >= iBmp->iSize.iWidth || y >= iBmp->iSize.iHeight) return;
    if (iClipOn && !iClip.Contains(TPoint(x, y))) return;
    TUint32& d = iBmp->iPx[y * iBmp->iSize.iWidth + x];
    if (a >= 255) { d = 0xFF000000 | (c & 0xFFFFFF); return; }
    TInt r = (((c >> 16) & 255) * a + ((d >> 16) & 255) * (255 - a)) / 255;
    TInt g = (((c >> 8) & 255) * a + ((d >> 8) & 255) * (255 - a)) / 255;
    TInt b = ((c & 255) * a + (d & 255) * (255 - a)) / 255;
    d = 0xFF000000 | (r << 16) | (g << 8) | b;
    }
void CBitmapContext::DrawRect(const TRect& r)
    {
    if (iBrushStyle == ESolidBrush)
        for (TInt y = r.iTl.iY; y < r.iBr.iY; y++) for (TInt x = r.iTl.iX; x < r.iBr.iX; x++) Blend(x, y, iBrush.v, 255);
    if (iPenStyle == ESolidPen)
        {
        for (TInt x = r.iTl.iX; x < r.iBr.iX; x++) { Blend(x, r.iTl.iY, iPen.v, 255); Blend(x, r.iBr.iY - 1, iPen.v, 255); }
        for (TInt y = r.iTl.iY; y < r.iBr.iY; y++) { Blend(r.iTl.iX, y, iPen.v, 255); Blend(r.iBr.iX - 1, y, iPen.v, 255); }
        }
    }
void CBitmapContext::DrawText(const TDesC& t, const TPoint& p)
    {
    if (!iFont) return;
    FT_Face fc = Sized(iFont);
    TInt pen = p.iX << 6;
    for (TInt i = 0; i < t.Length(); i++)
        {
        FT_Load_Char(fc, t[i], FT_LOAD_RENDER);
        FT_GlyphSlot g = fc->glyph;
        TInt gx = (pen >> 6) + g->bitmap_left, gy = p.iY - g->bitmap_top;
        for (TUint yy = 0; yy < g->bitmap.rows; yy++)
            for (TUint xx = 0; xx < g->bitmap.width; xx++)
                {
                TInt a = g->bitmap.buffer[yy * g->bitmap.pitch + xx];
                if (a) Blend(gx + xx, gy + yy, iPen.v, a);
                }
        pen += g->advance.x;
        }
    }
void CBitmapContext::BitBlt(const TPoint&, const CFbsBitmap*) {}
void CBitmapContext::BitBlt(const TPoint&, const CFbsBitmap*, const TRect&) {}

// ---- cone
static CEikonEnv gEnv;
CCoeEnv* CCoeEnv::Static() { return &gEnv; }
CEikonEnv* CEikonEnv::Static() { return &gEnv; }
const CFont* CCoeEnv::NormalFont() const { static CFont f(20, 0); return &f; }
TInt gHostScreenW = 360, gHostScreenH = 640;
CCoeControl::CCoeControl() : iCoeEnv(&gEnv) {}
void CCoeControl::SetExtentToWholeScreen() { iRect = TRect(0, 0, gHostScreenW, gHostScreenH); }
void CCoeControl::DrawNow() const {}
CWindowGc& CCoeControl::SystemGc() const { static CWindowGc g; return g; }
