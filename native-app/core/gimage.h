// gimage: a 32-bit pixel view (0x00RRGGBB), the layout of an EColor16MU bitmap.
#ifndef GL_GIMAGE_H
#define GL_GIMAGE_H
#include "gtypes.h"
namespace gl {
struct Image
{
    u32* px;
    int w, h, stride;            // stride in pixels
};
}
#endif
