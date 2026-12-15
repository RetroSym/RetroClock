#include "hgfx.h"
class RAknKeyLock { public: TInt Connect() { return KErrNotSupported; } void Close() {} TBool IsKeyLockEnabled() { return EFalse; } void DisableWithoutNote() {} void EnableWithoutNote() {} };
