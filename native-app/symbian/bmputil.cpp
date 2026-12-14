// bmputil: see bmputil.h
#include "bmputil.h"

gl::Image BmpImage(CFbsBitmap& aBmp)
    {
    gl::Image im;
    TSize s = aBmp.SizeInPixels();
    im.w = s.iWidth;
    im.h = s.iHeight;
    if (aBmp.DisplayMode() != EColor16MU && aBmp.DisplayMode() != EColor16MA)
        {
        im.px = NULL;
        im.stride = 0;
        return im;
        }
    im.px = (gl::u32*)aBmp.DataAddress();
    im.stride = CFbsBitmap::ScanLineLength(s.iWidth, aBmp.DisplayMode()) / 4;
    return im;
    }
