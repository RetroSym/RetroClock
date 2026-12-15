// host stand-in: the RemCon types volkeys.h names (the volume keys do nothing on the PC)
#ifndef H_REMCON
#define H_REMCON
#include "hsym.h"
enum TRemConCoreApiOperationId { ERemConCoreApiVolumeUp = 0x41, ERemConCoreApiVolumeDown = 0x42,
    ERemConCoreApiPlay = 0x44, ERemConCoreApiStop = 0x45, ERemConCoreApiPause = 0x46,
    ERemConCoreApiRewind = 0x48, ERemConCoreApiFastForward = 0x49, ERemConCoreApiForward = 0x4b,
    ERemConCoreApiBackward = 0x4c, ERemConCoreApiPausePlayFunction = 0x61 };
enum TRemConCoreApiButtonAction { ERemConCoreApiButtonPress, ERemConCoreApiButtonRelease, ERemConCoreApiButtonClick };
enum TRemConCoreApiPlaybackSpeed { ERemConCoreApiPlaybackSpeedX1 = 0 };
class MRemConCoreApiTargetObserver {};
class CRemConInterfaceSelector : public CBase {};
class CRemConCoreApiTarget : public CBase {};
#endif
