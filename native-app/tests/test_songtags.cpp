// tests for core/songtags: title, artist and album from ID3v2.2 / 2.3 / 2.4, ID3v1 and MP4
// tags, built here byte by byte, with a big cover picture in front that must be skipped.
#include "check.h"
#include "../core/songtags.h"
using namespace gl;

// a song file in memory that counts how many bytes were read
struct MemSource : public ByteSource
{
    u8 b[200000];
    int n;
    long long readBytes;
    MemSource() : n(0), readBytes(0) {}
    int read(i64 pos, u8* buf, int len)
    {
        if (pos < 0 || pos >= n) return 0;
        if (pos + len > n) len = n - (int)pos;
        memcpy(buf, b + pos, len);
        readBytes += len;
        return len;
    }
    void put(const void* p, int len) { memcpy(b + n, p, len); n += len; }
    void put8(int v) { b[n++] = (u8)v; }
    void put32(u32 v) { put8(v >> 24); put8(v >> 16); put8(v >> 8); put8(v); }
    void putSafe(u32 v) { put8((v >> 21) & 0x7F); put8((v >> 14) & 0x7F); put8((v >> 7) & 0x7F); put8(v & 0x7F); }
    void zeros(int len) { memset(b + n, 0, len); n += len; }
};

// ID3v2 header; returns where the size goes
static int id3Header(MemSource& s, int ver)
{
    s.put("ID3", 3); s.put8(ver); s.put8(0); s.put8(0);
    int at = s.n;
    s.putSafe(0);
    return at;
}
static void id3Size(MemSource& s, int at)
{
    u32 v = s.n - 10;
    s.b[at] = (v >> 21) & 0x7F; s.b[at + 1] = (v >> 14) & 0x7F; s.b[at + 2] = (v >> 7) & 0x7F; s.b[at + 3] = v & 0x7F;
}
static void frame(MemSource& s, int ver, const char* id, int enc, const void* text, int len)
{
    if (ver == 2) { s.put(id, 3); u32 v = len + 1; s.put8(v >> 16); s.put8(v >> 8); s.put8(v); }
    else { s.put(id, 4); if (ver == 4) s.putSafe(len + 1); else s.put32(len + 1); s.put8(0); s.put8(0); }
    s.put8(enc);
    s.put(text, len);
}

static void atom(MemSource& s, const char* type, int bodyLen) { s.put32(bodyLen + 8); s.put(type, 4); }

int main()
{
    char o[16];
    // the text helpers
    static const u8 kLat[] = { 'C', 'a', 'f', 0xE9, ' ', ' ' };
    char u[32];
    latin1ToUtf8(kLat, 6, u, sizeof(u));
    CHECK_STR(u, "Caf\xC3\xA9");
    latin1ToUtf8(kLat, 6, o, 5);            // no room for the 2-byte character: cut before it
    CHECK_STR(o, "Caf");
    static const u8 kU16[] = { 0xFF, 0xFE, 'H', 0, 'i', 0, 0x3D, 0xD8, 0x00, 0xDE, 0, 0, 'x', 0 };
    utf16ToUtf8(kU16, sizeof(kU16), false, u, sizeof(u));
    CHECK_STR(u, "Hi\xF0\x9F\x98\x80");      // a surrogate pair, stops at the 0
    static const u8 kU16be[] = { 0x09, 0x39, 0x09, 0x3F };   // Devanagari, big endian, no BOM
    utf16ToUtf8(kU16be, sizeof(kU16be), true, u, sizeof(u));
    CHECK_STR(u, "\xE0\xA4\xB9\xE0\xA4\xBF");

    SongTags t;
    // ID3v2.3 with a 100 KB cover picture first: found, and the picture is not read
    {
        MemSource s;
        int at = id3Header(s, 3);
        s.put("APIC", 4); s.put32(100000); s.put8(0); s.put8(0); s.zeros(100000);
        static const u8 kTitle[] = { 0xFF, 0xFE, 'T', 0, 'u', 0, 'm', 0, ' ', 0, 'H', 0, 'i', 0 };
        frame(s, 3, "TIT2", 1, kTitle, sizeof(kTitle));
        frame(s, 3, "TPE1", 0, "A.R. Rahman", 11);
        frame(s, 3, "TALB", 3, "Roja\0", 5);
        s.zeros(500);                       // padding
        id3Size(s, at);
        s.zeros(3000);                      // the audio
        CHECK(readSongTags(s, s.n, t));
        CHECK_STR(t.title, "Tum Hi");
        CHECK_STR(t.artist, "A.R. Rahman");
        CHECK_STR(t.album, "Roja");
        CHECK(s.readBytes < 2000);
    }
    // ID3v2.4 (sync-safe frame sizes), album artist when there is no artist
    {
        MemSource s;
        int at = id3Header(s, 4);
        frame(s, 4, "TIT2", 3, "Song", 4);
        frame(s, 4, "TPE2", 3, "Band", 4);
        id3Size(s, at);
        CHECK(readSongTags(s, s.n, t));
        CHECK_STR(t.title, "Song");
        CHECK_STR(t.artist, "Band");
        CHECK_STR(t.album, "");
    }
    // ID3v2.2 (3-letter frames)
    {
        MemSource s;
        int at = id3Header(s, 2);
        frame(s, 2, "TT2", 0, "Old", 3);
        frame(s, 2, "TP1", 0, "Someone", 7);
        frame(s, 2, "TAL", 0, "Record", 6);
        id3Size(s, at);
        CHECK(readSongTags(s, s.n, t));
        CHECK_STR(t.title, "Old");
        CHECK_STR(t.artist, "Someone");
        CHECK_STR(t.album, "Record");
    }
    // ID3v1 only, and ID3v1 filling what ID3v2 left empty
    {
        MemSource s;
        s.zeros(5000);
        u8 v1[128];
        memset(v1, 0, sizeof(v1));
        memcpy(v1, "TAG", 3);
        memcpy(v1 + 3, "Title one                     ", 30);
        memcpy(v1 + 33, "Artist", 6);
        memcpy(v1 + 63, "Album", 5);
        s.put(v1, 128);
        CHECK(readSongTags(s, s.n, t));
        CHECK_STR(t.title, "Title one");
        CHECK_STR(t.artist, "Artist");
        CHECK_STR(t.album, "Album");

        MemSource s2;
        int at = id3Header(s2, 3);
        frame(s2, 3, "TIT2", 0, "From v2", 7);
        id3Size(s2, at);
        s2.zeros(100);
        s2.put(v1, 128);
        CHECK(readSongTags(s2, s2.n, t));
        CHECK_STR(t.title, "From v2");
        CHECK_STR(t.artist, "Artist");
    }
    // MP4 / M4A
    {
        MemSource s;
        atom(s, "ftyp", 8); s.put("M4A \0\0\0\0", 8);
        atom(s, "mdat", 20000); s.zeros(20000);
        // moov > udta > meta > ilst > (c)nam, (c)ART, (c)alb
        const char* names[3] = { "\xA9nam", "\xA9" "ART", "\xA9" "alb" };
        const char* vals[3] = { "Kun Faya Kun", "Mohit Chauhan", "Rockstar" };
        int item = 0;
        for (int i = 0; i < 3; i++) item += 8 + 16 + (int)strlen(vals[i]);
        int ilst = 8 + item, meta = 8 + 4 + ilst, udta = 8 + meta, moov = 8 + udta;   // whole atoms
        atom(s, "moov", moov - 8);
        atom(s, "udta", udta - 8);
        atom(s, "meta", meta - 8); s.put32(0);     // version and flags
        atom(s, "ilst", ilst - 8);
        for (int i = 0; i < 3; i++)
        {
            int l = (int)strlen(vals[i]);
            atom(s, names[i], 16 + l);
            atom(s, "data", 8 + l); s.put32(1); s.put32(0); s.put(vals[i], l);
        }
        CHECK(readSongTags(s, s.n, t));
        CHECK_STR(t.title, "Kun Faya Kun");
        CHECK_STR(t.artist, "Mohit Chauhan");
        CHECK_STR(t.album, "Rockstar");
        CHECK(s.readBytes < 500);
    }
    // nothing to find: no tags, broken sizes, empty
    {
        MemSource s;
        s.zeros(1000);
        CHECK(!readSongTags(s, s.n, t));
        CHECK_STR(t.title, "");
        MemSource b;
        int at = id3Header(b, 3);
        b.put("TIT2", 4); b.put32(0x7FFFFFF0); b.put8(0); b.put8(0);
        id3Size(b, at);
        CHECK(!readSongTags(b, b.n, t));
        CHECK(!readSongTags(b, 0, t));
        MemSource m;
        atom(m, "ftyp", 0); atom(m, "moov", 0x7FFFFF00);
        CHECK(!readSongTags(m, m.n, t));
    }
    // a long title is cut on a whole character
    {
        MemSource s;
        int at = id3Header(s, 3);
        char longT[300];
        for (int i = 0; i < 300; i += 2) { longT[i] = (char)0xC3; longT[i + 1] = (char)0xA9; }
        frame(s, 3, "TIT2", 3, longT, 300);
        id3Size(s, at);
        CHECK(readSongTags(s, s.n, t));
        CHECK_INT(strlen(t.title), 94);
    }
    TEST_DONE("songtags");
}
