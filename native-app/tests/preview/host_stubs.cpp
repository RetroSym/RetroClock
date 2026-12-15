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

// ---- tones: a fixed list like the 808's (PREVIEW_CANSET=1 shows the phone that lets the
// app set the tone); tones.cpp itself needs the phone's repository and audio
#include "tones.h"
#include "../../core/clock.h"
#include "../../core/ctime.h"
static const char* const KHostTones[] = {
    "E:\\Sounds\\Digital\\Morning_birds.mp3",
    "Z:\\Data\\Sounds\\Digital\\Alarm.aac", "Z:\\Data\\Sounds\\Digital\\Analog_alarm.aac",
    "Z:\\Data\\Sounds\\Digital\\Bells.aac", "Z:\\Data\\Sounds\\Digital\\Nokia_tune.aac",
    "Z:\\Data\\Sounds\\Digital\\Sunrise.aac", "Z:\\Data\\Sounds\\Digital\\Wake_up.aac", 0 };
static void HostPath(const char* a, TDes& o) { o.Zero(); for (; *a && o.Length() < o.MaxLength(); a++) o.Append(TChar(*a)); }
CTones* CTones::NewL(RFs& aFs) { CTones* t = new CTones(aFs); t->ConstructL(); return t; }
void CTones::ConstructL() { Refresh(); }
CTones::~CTones() {}
void CTones::Refresh()
    {
    iCount = 0;
    for (TInt i = 0; KHostTones[i]; i++) { HostPath(KHostTones[i], iPath[i]); iBuiltin[i] = KHostTones[i][0] == 'Z'; iCount++; }
    HostPath("Z:\\Data\\Sounds\\Digital\\Alarm.aac", iCurrent);
    iCanSet = getenv("PREVIEW_CANSET") != 0;
    }
void CTones::AddDir(const TDesC&, TBool) {}
void CTones::Name(TInt aIdx, TDes& aOut) const { ToneName(iPath[aIdx], aOut); }
TInt CTones::CurrentIdx() const { for (TInt i = 0; i < iCount; i++) if (iPath[i].Compare(iCurrent) == 0) return i; return -1; }
void CTones::CurrentName(TDes& aOut) const { ToneName(iCurrent, aOut); }
TInt CTones::Set(TInt aIdx) { if (!iCanSet) return KErrPermissionDenied; iCurrent.Copy(iPath[aIdx]); return KErrNone; }
void CTones::Preview(TInt aIdx) { iPreview = aIdx; }
void CTones::StopPreview() { iPreview = -1; }
TInt CTones::Previewing() const { return iPreview; }
TInt CTones::StopCb(TAny*) { return 0; }
TInt CTones::OpenClockSettings() { return KErrNone; }
void ToneName(const TDesC& aPath, TDes& aOut)
    {
    char p[512]; TInt n = 0;
    for (TInt i = 0; i < aPath.Length() && n < 510; i++) p[n++] = (char)aPath[i];
    p[n] = 0;
    char b[512]; gl::Text t(b, sizeof(b)); gl::toneTitle(p, t);
    HostPath(t.str(), aOut);
    }
