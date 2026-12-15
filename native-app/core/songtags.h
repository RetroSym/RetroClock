// songtags: a song's title, artist and album from its own tags, so the sound page can sort
// songs by artist and album as RetroYTM does. Reads ID3v2 (2.2, 2.3, 2.4) and ID3v1 in MP3
// files and the iTunes tags in M4A / MP4 / AAC-in-MP4 files. It reads only the few bytes it
// needs (frame headers, then the text frames), so a big cover picture is skipped, not read.
// Text comes out as UTF-8, trimmed; a tag that is missing stays "".
#ifndef GL_SONGTAGS_H
#define GL_SONGTAGS_H
#include "gtypes.h"

namespace gl {

enum { kTagTitleCap = 96, kTagNameCap = 64 };

struct SongTags
{
    char title[kTagTitleCap];
    char artist[kTagNameCap];
    char album[kTagNameCap];
};

// where the bytes come from (a file on the phone, a buffer in the tests)
class ByteSource
{
public:
    virtual ~ByteSource() {}
    // up to len bytes from pos; returns how many it read (0 at the end or on an error)
    virtual int read(i64 pos, u8* buf, int len) = 0;
};

// fills out (cleared first) from the song's tags; aSize is the file's length.
// Returns true when it found a title, an artist or an album.
bool readSongTags(ByteSource& src, i64 aSize, SongTags& out);

// UTF-8 helpers the tests use too: Latin-1 / UTF-16 text to UTF-8, trimmed, cut on a whole
// character to fit cap (with its 0)
void latin1ToUtf8(const u8* in, int len, char* out, int cap);
void utf16ToUtf8(const u8* in, int len, bool bigEndian, char* out, int cap);

} // namespace gl
#endif
