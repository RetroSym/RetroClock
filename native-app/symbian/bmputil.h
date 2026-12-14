// bmputil: the back buffer's pixels as a core image. Bitmaps are EColor16MU (0x00RRGGBB
// per 32-bit word: the same layout as gl::Image), so the smooth shapes are drawn straight
// into the bitmap memory between LockHeap() and UnlockHeap().
#ifndef RC_BMPUTIL_H
#define RC_BMPUTIL_H
#include <fbs.h>
#include "../core/gimage.h"

class TBmpLock
    {
public:
    TBmpLock(CFbsBitmap& aAny) : iBmp(aAny) { iBmp.LockHeap(); }
    ~TBmpLock() { iBmp.UnlockHeap(); }
private:
    CFbsBitmap& iBmp;
    };
gl::Image BmpImage(CFbsBitmap& aBmp);         // call while locked; px NULL when not 32-bit
#endif
