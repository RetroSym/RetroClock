// host_stubs: the phone-only parts the preview does without (log file, watchdog, ringer).
#include "hgfx.h"
#include "ui_log.h"
#include "ringer.h"
#include <stdio.h>
volatile TInt gHbFrames, gHbIdle, gHbBeat;
const char* volatile gHbStage;
extern TInt64 gHostMonoUs;
TInt64 gHostMonoUs = 1000000;
void UiLogOpen() {}
void UiLogClose() {}
void UiLog(TRefByValue<const TDesC> aFmt, ...)
    {
    if (!getenv("PREVIEW_LOG")) return;
    TBuf<256> b; va_list ap; va_start(ap, aFmt); b.AppendFormatList(aFmt, ap); va_end(ap);
    for (TInt i = 0; i < b.Length(); i++) fputc(b[i], stderr); fputc('\n', stderr);
    }
TInt64 UiNowUs() { return gHostMonoUs; }
void UiWatchdogStart() {}
void UiWatchdogStop() {}
CRinger* CRinger::NewL() { return new CRinger; }
CRinger::~CRinger() {}
void CRinger::Start(TBool) { iOn = ETrue; }
void CRinger::Stop() { iOn = EFalse; }
void CRinger::ConstructL() {}
void CRinger::MapcInitComplete(TInt, const TTimeIntervalMicroSeconds&) {}
void CRinger::MapcPlayComplete(TInt) {}
TInt CRinger::PulseCb(TAny*) { return 0; }
