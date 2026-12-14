// vfont: the clock's big numbers, drawn as smooth strokes instead of font bitmaps, so a
// 120-pixel "12:27" has clean anti-aliased edges at any size and weight. Monoline digits
// of our own design; every digit is as wide as the others, so running times do not jump.
// Covers 0-9 : . - and space. Portable C++98 on top of core/aa.
#ifndef GL_VFONT_H
#define GL_VFONT_H
#include "aa.h"

namespace gl {

enum VfWeight { kVfThin = 0, kVfLight, kVfRegular, kVfBold };

// stroke width in path units (1/256 px) for a height in path units
int vfStroke(int height, int weight);
// how far the pen moves after c, path units (0 for characters it does not draw)
int vfAdvance(char c, int height);
// width of a whole string, path units (no space after the last character)
int vfWidth(const char* s, int height);
// adds character c with its top left corner at (x, y) (path units), height = digit height
void vfAddChar(AaPath& p, char c, int x, int y, int height, int weight);
// adds a whole string; returns the width (as vfWidth)
int vfAddText(AaPath& p, const char* s, int x, int y, int height, int weight);

} // namespace gl
#endif
