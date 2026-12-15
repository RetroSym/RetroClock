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
void CRinger::Start(TBool) { iOn = ETrue; iMode = ETimer; }
void CRinger::StartAlarm(const TDesC&, TInt, TBool, TBool) { iOn = ETrue; iMode = EAlarm; }
void CRinger::Preview(const TDesC& aTone, TInt) { iOn = ETrue; iMode = EPreview; iTone.Copy(aTone); }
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
void CTones::ConstructL() { iPlayer = CRinger::NewL(); Refresh(); }
CTones::~CTones() { delete iPlayer; }
void CTones::Refresh()
    {
    iCount = 0;
    for (TInt i = 0; KHostTones[i]; i++) { HostPath(KHostTones[i], iPath[i]); iBuiltin[i] = KHostTones[i][0] == 'Z'; iCount++; }
    // PREVIEW_PLAYING=n: show sound n (-1 chime) playing
    const char* pp = getenv("PREVIEW_PLAYING");
    if (pp) { TInt n = atoi(pp); if (n < 0) iPreview.Zero(); else iPreview.Copy(iPath[n]); iPlayer->Preview(iPreview, 7); }
    }
void CTones::AddDir(const TDesC&, TBool) {}
void CTones::Name(TInt aIdx, TDes& aOut) const { ToneName(iPath[aIdx], aOut); }
void CTones::Preview(const TDesC& aTone, TInt aVolume) { iPreview.Copy(aTone); iPlayer->Preview(aTone, aVolume); }
void CTones::StopPreview() { iPlayer->Stop(); }
TBool CTones::Previewing() const { return iPlayer->Previewing(); }
TBool CTones::Previewing(const TDesC& aTone) const { return iPlayer->Previewing() && iPreview.CompareF(aTone) == 0; }
void ToneName(const TDesC& aPath, TDes& aOut)
    {
    if (aPath.Length() == 0) { aOut.Copy(_L("Chime")); return; }
    if (aPath.Compare(_L("-")) == 0) { aOut.Copy(_L("Silent")); return; }
    char p[512]; TInt n = 0;
    for (TInt i = 0; i < aPath.Length() && n < 510; i++) p[n++] = (char)aPath[i];
    p[n] = 0;
    char b[512]; gl::Text t(b, sizeof(b)); gl::toneTitle(p, t);
    HostPath(t.str(), aOut);
    }
