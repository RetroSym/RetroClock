// host_stubs: the phone-only parts the preview does without (log file, watchdog, ringer).
#include "hgfx.h"
#include "ui_log.h"
#include "ringer.h"
#include "volkeys.h"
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
CRinger* CRinger::NewL(RFs& aFs) { return new CRinger(aFs); }
CRinger::~CRinger() {}
void CRinger::Start(TBool) { iOn = ETrue; iMode = ETimer; }
void CRinger::StartAlarm(const TDesC&, TInt, TBool, TBool) { iOn = ETrue; iMode = EAlarm; }
void CRinger::Preview(const TDesC& aTone, TInt) { iOn = ETrue; iMode = EPreview; iTone.Copy(aTone); }
void CRinger::Stop() { iOn = EFalse; }
void CRinger::SetVolume(TInt aVolume) { iVolume = aVolume; }
void CRinger::ConstructL() {}
void CRinger::MapcInitComplete(TInt, const TTimeIntervalMicroSeconds&) {}
void CRinger::MapcPlayComplete(TInt) {}
TInt CRinger::PulseCb(TAny*) { return 0; }
void CRinger::MatoPrepareComplete(TInt) {}
void CRinger::MatoPlayComplete(TInt) {}

// ---- tones: a fixed list like the 808's (PREVIEW_CANSET=1 shows the phone that lets the
// app set the tone); tones.cpp itself needs the phone's repository and audio
#include "tones.h"
#include "../../core/clock.h"
#include "../../core/ctime.h"
#include "../../core/sounds.h"
static const char* const KHostTones[] = {
    "E:\\Sounds\\Digital\\Morning_birds.mp3",
    "Z:\\Data\\Sounds\\Digital\\Alarm.aac", "Z:\\Data\\Sounds\\Digital\\Analog_alarm.aac",
    "Z:\\Data\\Sounds\\Digital\\Bells.aac", "Z:\\Data\\Sounds\\Digital\\Nokia_tune.aac",
    "Z:\\Data\\Sounds\\Digital\\Sunrise.aac", "Z:\\Data\\Sounds\\Digital\\Wake_up.aac", 0 };
static void HostPath(const char* a, TDes& o) { o.Zero(); for (; *a && o.Length() < o.MaxLength(); a++) o.Append(TChar(*a)); }
CTones* CTones::NewL(RFs& aFs) { CTones* t = new CTones(aFs); t->ConstructL(); return t; }
void CTones::ConstructL() { iPlayer = CRinger::NewL(iFs); iSearch = NULL; }
CTones::~CTones() { delete iPlayer; iPath.ResetAndDestroy(); iTitle.ResetAndDestroy(); iArtist.ResetAndDestroy(); iAlbum.ResetAndDestroy(); }
// PREVIEW_SONGS=n: list n made-up songs; PREVIEW_SEARCHING=1: the song search still running
// each song: its path, then its title, artist and album tags ("" none)
static const char* const KHostSongs[] = {
    "E:\\Music\\A.R. Rahman\\Jai Ho.mp3", "Jai Ho", "A.R. Rahman", "Slumdog Millionaire",
    "E:\\Music\\Coldplay\\Clocks.mp3", "Clocks", "Coldplay", "A Rush of Blood to the Head",
    "E:\\Music\\Coldplay\\Yellow.mp3", "Yellow", "Coldplay", "Parachutes",
    "E:\\Music\\Here Comes the Sun.m4a", "Here Comes the Sun", "The Beatles", "Abbey Road",
    "E:\\Music\\Ilaiyaraaja\\Ilaya Nila.mp3", "Ilaya Nila", "Ilaiyaraaja", "Payanangal Mudivathillai",
    "F:\\Songs\\track01.mp3", "", "", "",
    "E:\\Music\\Coldplay\\Fix You.mp3", "Fix You", "Coldplay", "X&Y",
    "F:\\Songs\\Morning Mood.mp3", "Morning Mood", "", "", 0 };
void CTones::Refresh()
    {
    if (iSearched) return;
    iSearched = ETrue;
    TInt songs = getenv("PREVIEW_SONGS") ? atoi(getenv("PREVIEW_SONGS")) : 6;
    for (TInt pass = 0; pass < 3; pass++)
        {
        TKind kind = pass == 0 ? EYours : (pass == 1 ? ESong : EPhone);
        const char* const* list = kind == ESong ? KHostSongs : KHostTones;
        TInt step = kind == ESong ? 4 : 1;
        for (TInt i = 0; list[i]; i += step)
            {
            if (kind == ESong && i / 4 >= songs) break;
            if (kind != ESong && (list[i][0] == 'Z') != (kind == EPhone)) continue;
            TFileName f;
            HostPath(list[i], f);
            InsertAt(iPath.Count(), f.AllocL(), kind);
            if (kind != ESong) continue;
            TBuf<96> t, a, b;
            HostPath(list[i + 1], t); HostPath(list[i + 2], a); HostPath(list[i + 3], b);
            if (t.Length() || a.Length() || b.Length()) SetTags(iPath.Count() - 1, t, a, b); else iTagged[iPath.Count() - 1] = 1;
            }
        }
    if (getenv("PREVIEW_SEARCHING")) PushDir(_L("E:\\"), 0);
    // PREVIEW_PLAYING=n: show sound n (-1 chime) playing
    const char* pp = getenv("PREVIEW_PLAYING");
    if (pp) { TInt n = atoi(pp); if (n < 0) iPreview.Zero(); else iPreview.Copy(*iPath[n]); iPlayer->Preview(iPreview, 7); }
    }
void CTones::PushDir(const TDesC& aDir, TInt aDepth) { iDirs.Append(aDir.AllocL()); iDepth.Append(aDepth); }
void CTones::Preview(const TDesC& aTone, TInt aVolume) { iPreview.Copy(aTone); iPlayer->Preview(aTone, aVolume); }
void CTones::StopPreview() { iPlayer->Stop(); }
TBool CTones::Previewing() const { return iPlayer->Previewing(); }
TBool CTones::Previewing(const TDesC& aTone) const { return iPlayer->Previewing() && iPreview.CompareF(aTone) == 0; }
void ToneName(const TDesC& aPath, TDes& aOut)
    {
    if (aPath.Compare(_L("-")) == 0) { aOut.Copy(_L("Silent")); return; }
    char p[512]; TInt n = 0;
    for (TInt i = 0; i < aPath.Length() && n < 510; i++) p[n++] = (char)aPath[i];
    p[n] = 0;
    TInt s = gl::soundIndex(p);
    if (s >= 0) { HostPath(gl::soundName(s), aOut); return; }
    char b[512]; gl::Text t(b, sizeof(b)); gl::toneTitle(p, t);
    HostPath(t.str(), aOut);
    }
TInt CRinger::Level() const { return iVolume; }
// the volume keys: nothing on the PC (volkeys.cpp is not built here)
CVolKeys::CVolKeys(MVolKeyObserver& aObs) : CActive(0), iObs(aObs) {}
CVolKeys* CVolKeys::NewL(MVolKeyObserver& aObs) { return new CVolKeys(aObs); }
CVolKeys::~CVolKeys() {}
TInt CVolKeys::Start() { return KErrNone; }
void CVolKeys::Stop() {}
void CVolKeys::RunL() {}
void CVolKeys::DoCancel() {}
void CVolKeys::MrccatoCommand(TRemConCoreApiOperationId, TRemConCoreApiButtonAction) {}
void CVolKeys::MrccatoPlay(TRemConCoreApiPlaybackSpeed, TRemConCoreApiButtonAction) {}
void CTones::SetPreviewVolume(TInt aVolume) { if (iPlayer->Previewing()) iPlayer->SetVolume(aVolume); }
