// songtags: see songtags.h
#include <string.h>
#include "songtags.h"

namespace gl {

namespace {

// appends code point c as UTF-8 if it fits (keeping room for the 0)
int putUtf8(u32 c, char* out, int at, int cap)
{
    u8 b[4];
    int n;
    if (c < 0x80) { b[0] = (u8)c; n = 1; }
    else if (c < 0x800) { b[0] = (u8)(0xC0 | (c >> 6)); b[1] = (u8)(0x80 | (c & 0x3F)); n = 2; }
    else if (c < 0x10000) { b[0] = (u8)(0xE0 | (c >> 12)); b[1] = (u8)(0x80 | ((c >> 6) & 0x3F)); b[2] = (u8)(0x80 | (c & 0x3F)); n = 3; }
    else { b[0] = (u8)(0xF0 | (c >> 18)); b[1] = (u8)(0x80 | ((c >> 12) & 0x3F)); b[2] = (u8)(0x80 | ((c >> 6) & 0x3F)); b[3] = (u8)(0x80 | (c & 0x3F)); n = 4; }
    if (at + n >= cap) return -1;
    memcpy(out + at, b, n);
    return at + n;
}

// spaces, tabs and control characters off both ends
void trim(char* s)
{
    int n = (int)strlen(s);
    while (n > 0 && (u8)s[n - 1] <= ' ') n--;
    s[n] = 0;
    int k = 0;
    while (s[k] && (u8)s[k] <= ' ') k++;
    if (k) memmove(s, s + k, n - k + 1);
}

// UTF-8 text as it is, cut at its first 0 and on a whole character
void utf8Copy(const u8* in, int len, char* out, int cap)
{
    int n = 0;
    while (n < len && in[n]) n++;
    if (n > cap - 1) { n = cap - 1; while (n > 0 && (in[n] & 0xC0) == 0x80) n--; }
    memcpy(out, in, n);
    out[n] = 0;
    trim(out);
}

u32 be32(const u8* p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
u32 syncsafe(const u8* p) { return ((u32)(p[0] & 0x7F) << 21) | ((u32)(p[1] & 0x7F) << 14) | ((u32)(p[2] & 0x7F) << 7) | (p[3] & 0x7F); }

// an ID3v2 text frame's body: the encoding byte, then the text
void id3Text(const u8* p, int len, char* out, int cap)
{
    out[0] = 0;
    if (len < 1) return;
    u8 enc = p[0];
    p++; len--;
    if (enc == 0) latin1ToUtf8(p, len, out, cap);
    else if (enc == 1) utf16ToUtf8(p, len, false, out, cap);      // with a BOM (little endian without)
    else if (enc == 2) utf16ToUtf8(p, len, true, out, cap);
    else utf8Copy(p, len, out, cap);
}

void take(char* dst, int cap, const u8* body, int len)
{
    if (dst[0]) return;     // the first one wins
    id3Text(body, len, dst, cap);
}

// ID3v2 at the start of the file; returns true if it found one
bool readId3v2(ByteSource& src, i64 aSize, SongTags& out)
{
    u8 h[10];
    if (src.read(0, h, 10) != 10 || memcmp(h, "ID3", 3) != 0) return false;
    int ver = h[3];
    if (ver < 2 || ver > 4) return false;
    i64 end = 10 + (i64)syncsafe(h + 6);
    if (end > aSize) end = aSize;
    i64 pos = 10;
    if (ver >= 3 && (h[5] & 0x40))      // extended header
    {
        u8 e[4];
        if (src.read(pos, e, 4) != 4) return true;
        pos += ver == 4 ? (i64)syncsafe(e) : (i64)be32(e) + 4;
    }
    int hl = ver == 2 ? 6 : 10;
    u8 body[512];
    for (int frames = 0; frames < 200 && pos + hl <= end; frames++)
    {
        u8 f[10];
        if (src.read(pos, f, hl) != hl) break;
        if (f[0] == 0) break;               // padding
        u32 size;
        char id[5];
        if (ver == 2) { memcpy(id, f, 3); id[3] = 0; size = ((u32)f[3] << 16) | ((u32)f[4] << 8) | f[5]; }
        else { memcpy(id, f, 4); id[4] = 0; size = ver == 4 ? syncsafe(f + 4) : be32(f + 4); }
        i64 data = pos + hl;
        pos = data + size;
        if (size == 0) continue;
        if (pos > end) break;
        char* dst = 0;
        int cap = 0;
        if (!strcmp(id, "TIT2") || !strcmp(id, "TT2")) { dst = out.title; cap = kTagTitleCap; }
        else if (!strcmp(id, "TPE1") || !strcmp(id, "TP1")) { dst = out.artist; cap = kTagNameCap; }
        else if (!strcmp(id, "TPE2") || !strcmp(id, "TP2")) { if (!out.artist[0]) { dst = out.artist; cap = kTagNameCap; } }
        else if (!strcmp(id, "TALB") || !strcmp(id, "TAL")) { dst = out.album; cap = kTagNameCap; }
        if (!dst) continue;
        // compressed or encrypted frames (2.3 / 2.4 flags) are left alone
        if (ver == 3 && (f[9] & 0xC0)) continue;
        if (ver == 4 && (f[9] & 0x0C)) continue;
        int n = size > sizeof(body) ? (int)sizeof(body) : (int)size;
        n = src.read(data, body, n);
        if (n > 0) take(dst, cap, body, n);
        if (out.title[0] && out.artist[0] && out.album[0]) break;
    }
    return true;
}

// ID3v1: the last 128 bytes, Latin-1, fills only what ID3v2 left empty
void readId3v1(ByteSource& src, i64 aSize, SongTags& out)
{
    if (aSize < 128) return;
    u8 t[128];
    if (src.read(aSize - 128, t, 128) != 128 || memcmp(t, "TAG", 3) != 0) return;
    if (!out.title[0]) latin1ToUtf8(t + 3, 30, out.title, kTagTitleCap);
    if (!out.artist[0]) latin1ToUtf8(t + 33, 30, out.artist, kTagNameCap);
    if (!out.album[0]) latin1ToUtf8(t + 63, 30, out.album, kTagNameCap);
}

// MP4: moov > udta > meta > ilst > (c)nam / (c)ART / aART / (c)alb > data
bool findAtom(ByteSource& src, i64 from, i64 to, const char* type, i64& body, i64& bodyEnd)
{
    i64 pos = from;
    for (int k = 0; k < 500 && pos + 8 <= to; k++)
    {
        u8 a[16];
        if (src.read(pos, a, 8) != 8) return false;
        i64 size = be32(a);
        int hl = 8;
        if (size == 1)
        {
            if (src.read(pos + 8, a + 8, 8) != 8) return false;
            size = ((i64)be32(a + 8) << 32) | be32(a + 12);
            hl = 16;
        }
        else if (size == 0) size = to - pos;
        if (size < hl) return false;
        if (!memcmp(a + 4, type, 4)) { body = pos + hl; bodyEnd = pos + size > to ? to : pos + size; return true; }
        pos += size;
    }
    return false;
}

bool readMp4(ByteSource& src, i64 aSize, SongTags& out)
{
    u8 h[8];
    if (src.read(0, h, 8) != 8 || memcmp(h + 4, "ftyp", 4) != 0) return false;
    i64 b, e;
    if (!findAtom(src, 0, aSize, "moov", b, e)) return true;
    if (!findAtom(src, b, e, "udta", b, e)) return true;
    if (!findAtom(src, b, e, "meta", b, e)) return true;
    b += 4;     // meta is a full atom: version and flags first
    if (!findAtom(src, b, e, "ilst", b, e)) return true;
    static const char* const kTypes[4] = { "\xA9nam", "\xA9" "ART", "aART", "\xA9" "alb" };
    for (int i = 0; i < 4; i++)
    {
        i64 ib, ie, db, de;
        if (!findAtom(src, b, e, kTypes[i], ib, ie) || !findAtom(src, ib, ie, "data", db, de)) continue;
        db += 8;    // type and locale
        if (de <= db) continue;
        u8 text[256];
        int n = de - db > (i64)sizeof(text) ? (int)sizeof(text) : (int)(de - db);
        n = src.read(db, text, n);
        if (n <= 0) continue;
        if (i == 0 && !out.title[0]) utf8Copy(text, n, out.title, kTagTitleCap);
        else if ((i == 1 || i == 2) && !out.artist[0]) utf8Copy(text, n, out.artist, kTagNameCap);
        else if (i == 3 && !out.album[0]) utf8Copy(text, n, out.album, kTagNameCap);
    }
    return true;
}

} // namespace

void latin1ToUtf8(const u8* in, int len, char* out, int cap)
{
    int at = 0;
    out[0] = 0;
    for (int i = 0; i < len && in[i]; i++)
    {
        int n = putUtf8(in[i], out, at, cap);
        if (n < 0) break;
        at = n;
    }
    out[at] = 0;
    trim(out);
}

void utf16ToUtf8(const u8* in, int len, bool bigEndian, char* out, int cap)
{
    int at = 0, i = 0;
    out[0] = 0;
    if (len >= 2 && in[0] == 0xFF && in[1] == 0xFE) { bigEndian = false; i = 2; }
    else if (len >= 2 && in[0] == 0xFE && in[1] == 0xFF) { bigEndian = true; i = 2; }
    for (; i + 1 < len; i += 2)
    {
        u32 c = bigEndian ? ((u32)in[i] << 8) | in[i + 1] : ((u32)in[i + 1] << 8) | in[i];
        if (c == 0) break;
        if (c >= 0xD800 && c < 0xDC00 && i + 3 < len)
        {
            u32 d = bigEndian ? ((u32)in[i + 2] << 8) | in[i + 3] : ((u32)in[i + 3] << 8) | in[i + 2];
            if (d >= 0xDC00 && d < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); i += 2; }
            else c = 0xFFFD;
        }
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        int n = putUtf8(c, out, at, cap);
        if (n < 0) break;
        at = n;
    }
    out[at] = 0;
    trim(out);
}

bool readSongTags(ByteSource& src, i64 aSize, SongTags& out)
{
    memset(&out, 0, sizeof(out));
    if (aSize <= 0) return false;
    if (!readMp4(src, aSize, out))
    {
        readId3v2(src, aSize, out);
        if (!out.title[0] || !out.artist[0] || !out.album[0]) readId3v1(src, aSize, out);
    }
    return out.title[0] || out.artist[0] || out.album[0];
}

} // namespace gl
