// The alarm editor (opened from an alarm's card, and right after + adds one) and the
// alarm's sound page (sound, volume, rising volume, with a preview on each tap). The editor
// and its sound page work on a copy: Save keeps it, the back arrow leaves the alarm as it was.
#include "screens.h"
#include "tones.h"
#include "../core/ctime.h"
#include "../core/sounds.h"

using namespace gl;

namespace {

// "Rings in 8 hr 50 min", "Rings in 25 min", "Rings in 3 days"
void UntilText(CClockView& v, const Alarm& a, TDes& aOut)
    {
    aOut.Zero();
    if (!a.on) { aOut.Copy(_L("Alarm is off")); return; }
    TInt64 now = v.Clock().NowLocal();
    TInt64 secs = nextOccurrence(now, a.hh, a.mm, a.days) - now;
    TInt mins = (TInt)((secs + 59) / 60);
    aOut.Copy(_L("Rings in "));
    if (mins >= 48 * 60) { aOut.AppendNum(mins / (24 * 60)); aOut.Append(_L(" days")); return; }
    TInt h = mins / 60, m = mins % 60;
    if (h) { aOut.AppendNum(h); aOut.Append(_L(" hr")); }
    if (m || !h) { if (h) aOut.Append(' '); aOut.AppendNum(m); aOut.Append(_L(" min")); }
    }

// "Morning birds, volume 7"
void SoundText(const Alarm& a, TDes& aOut)
    {
    TFileName tone;
    Utf8(a.tone, tone);
    ToneName(tone, aOut);
    if (a.tone[0] == '-' && !a.tone[1]) return;     // silent
    aOut.Append(_L(", volume "));
    aOut.AppendNum(a.volume);
    }

// ------------------------------------------------------------------ editor
enum { KEdNone = 0, KEdTime, KEdToggle, KEdDay, KEdName, KEdSound, KEdVibrate, KEdDelete, KEdSave };

class CAlarmEditor : public CScreen, public MTextOwner
    {
public:
    CAlarmEditor(CClockView& aView, const Alarm& aAlarm, TBool aNew)
        : CScreen(aView), iA(aAlarm), iNew(aNew), iPress(KEdNone), iPressArg(0) {}
    void Title(TDes& aOut) const
        {
        if (iA.wake) aOut.Copy(_L("Wake-up alarm"));
        else aOut.Copy(iNew ? _L("New alarm") : _L("Edit alarm"));
        }
    TBool Page() const { return ETrue; }
    TBool Live() const { return EFalse; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    void TimePicked(TInt aId, TInt aHh, TInt aMm);
    void TextEntered(TInt aId, const TDesC& aText);
    // the volume keys set this alarm's volume (kept when it is saved)
    TBool WantsVolumeKeys() const { return ETrue; }
    TBool VolumeKey(TInt aDir)
        {
        iA.volume = Max(1, Min(10, iA.volume + aDir));
        TBuf<32> t;
        t.Format(_L("Alarm volume %d"), iA.volume);
        iView.Toast(t);
        return ETrue;
        }
private:
    struct TLay
        {
        TRect time, edit, status, toggle, days[7], name, sound, vibrate, vibToggle, del, save;
        TInt dayBit[7];
        TInt toggleX, toggleY;
        };
    void Layout(TUiPainter* aP, TLay& k);
    TInt HitAt(const TPoint& aPt, TInt& aArg);
    void Row(TUiPainter& aP, const TRect& r, TInt aIcon, const TDesC& aTitle, const TDesC& aValue, TBool aPressed);
    void Save();
    TRect iArea;
    Alarm iA;
    TBool iNew;
    TInt iPress, iPressArg;
    };

void CAlarmEditor::Layout(TUiPainter* aP, TLay& k)
    {
    CClockView& v = iView;
    TInt w = iArea.Width();
    TInt y = iArea.iTl.iY + v.U(14);
    // the time, big, and an Edit button beside it
    TInt th = v.U(60);
    TInt tw = aP ? v.TimeWidth(*aP, iA.hh, iA.mm, th, v.U(24)) : v.U(190);
    k.time.SetRect(v.U(16), y - v.U(6), v.U(24) + tw + v.U(8), y + th + v.U(6));
    TInt ex = Min(v.U(24) + tw + v.U(18), w - v.U(100));
    k.edit.SetRect(ex, y + th / 2 - v.U(20), ex + v.U(84), y + th / 2 + v.U(20));
    y += th + v.U(22);
    // on / off, and when it rings
    k.status.SetRect(0, y, w, y + v.U(48));
    k.toggleX = w - v.U(76);
    k.toggleY = y + v.U(8);
    k.toggle = v.ToggleRect(k.toggleX, k.toggleY);
    k.toggle.Grow(v.U(12), v.U(10));
    y += v.U(58);
    // days, in the phone's week order
    TInt cs = v.U(40);
    TInt gap = (w - v.U(40) - 7 * cs) / 6;
    TInt first = v.FirstWeekday();
    for (TInt i = 0; i < 7; i++)
        {
        TInt wd = (first + i) % 7;          // 0 Monday .. 6 Sunday
        k.dayBit[i] = 1 << wd;
        TInt x = v.U(20) + i * (cs + gap);
        k.days[i].SetRect(x, y, x + cs, y + cs);
        }
    y += cs + v.U(22);
    // name and sound
    TInt rh = v.U(68);
    k.name.SetRect(v.U(12), y, w - v.U(12), y + rh);
    y += rh + v.U(8);
    k.sound.SetRect(v.U(12), y, w - v.U(12), y + rh);
    y += rh + v.U(8);
    TInt vh = v.U(56);
    k.vibrate.SetRect(v.U(12), y, w - v.U(12), y + vh);
    k.vibToggle = v.ToggleRect(w - v.U(80), y + (vh - v.U(32)) / 2);
    // Delete and Save at the bottom
    TInt by = iArea.iBr.iY - v.U(72);
    TInt bh = v.U(52);
    if (iA.wake || iNew)
        {
        // the wake-up alarm stays (it can be switched off); a new alarm needs no Delete
        k.del = TRect();
        k.save.SetRect(v.U(16), by, w - v.U(16), by + bh);
        }
    else
        {
        TInt half = (w - v.U(32) - v.U(12)) / 2;
        k.del.SetRect(v.U(16), by, v.U(16) + half, by + bh);
        k.save.SetRect(w - v.U(16) - half, by, w - v.U(16), by + bh);
        }
    }

void CAlarmEditor::Row(TUiPainter& aP, const TRect& r, TInt aIcon, const TDesC& aTitle, const TDesC& aValue, TBool aPressed)
    {
    CClockView& v = iView;
    aP.RRect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, v.U(18), aPressed ? KUiCard2 : KUiCard);
    TInt cy = r.Center().iY;
    aP.Icon(aIcon, r.iTl.iX + v.U(28), cy, v.U(22), KUiSub);
    aP.Text(r.iTl.iX + v.U(56), r.iTl.iY + v.U(12), aTitle, KUiFg, v.U(16));
    aP.TextFit(r.iTl.iX + v.U(56), r.iTl.iY + v.U(37), aValue, KUiSub, v.U(14), r.Width() - v.U(100));
    aP.Icon(EIcChevron, r.iBr.iX - v.U(24), cy, v.U(16), KUiDim);
    }

void CAlarmEditor::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iArea = aArea;
    CClockView& v = iView;
    TLay k;
    Layout(&aP, k);
    // time + Edit
    if (iPress == KEdTime)
        aP.RRect(k.time.iTl.iX, k.time.iTl.iY, k.time.iBr.iX, k.time.iBr.iY, v.U(14), KUiCard2);
    v.DrawTime(aP, v.U(24), k.time.iTl.iY + v.U(6), iA.hh, iA.mm, v.U(60), kVfRegular,
               iA.on ? KUiFg : KUiSub, v.U(24));
    v.DrawPill(aP, k.edit, _L("Edit"), iPress == KEdTime ? UiBlend(KUiPill, 0xFFFFFF, 120) : KUiPill, KUiAcc, v.U(15));
    // status + switch
    TBuf<96> st;
    UntilText(v, iA, st);
    aP.TextFit(v.U(24), k.status.iTl.iY + v.U(14), st, iA.on ? KUiFg : KUiSub, v.U(15), k.toggleX - v.U(36));
    v.DrawToggle(aP, k.toggleX, k.toggleY, iA.on);
    // days
    for (TInt i = 0; i < 7; i++)
        {
        TRect& r = k.days[i];
        TBool sel = (iA.days & k.dayBit[i]) != 0;
        TPoint c = r.Center();
        TInt rad = r.Width() / 2;
        if (sel) aP.Circle(c.iX, c.iY, rad, KUiAcc);
        else aP.Ring(c.iX, c.iY, rad, KUiLine, v.U(1));
        TInt wd = 0;
        while ((1 << wd) != k.dayBit[i]) wd++;
        TBuf<2> l;
        Utf8(weekdayLetter(wd), l);
        aP.TextCentre(c.iX, c.iY - v.U(9), l, sel ? KUiOnAcc : KUiFg, v.U(15), ETrue);
        }
    // name and sound
    TBuf<kLabelCap> nm;
    if (iA.label[0]) Utf8(iA.label, nm);
    else nm.Copy(_L("None"));
    Row(aP, k.name, EIcLabel, _L("Alarm name"), nm, iPress == KEdName);
    TBuf<KMaxFileName + 24> snd;
    SoundText(iA, snd);
    Row(aP, k.sound, EIcBell, _L("Sound"), snd, iPress == KEdSound);
    TRect& vr = k.vibrate;
    aP.RRect(vr.iTl.iX, vr.iTl.iY, vr.iBr.iX, vr.iBr.iY, v.U(18), iPress == KEdVibrate ? KUiCard2 : KUiCard);
    aP.Icon(EIcVibrate, vr.iTl.iX + v.U(28), vr.Center().iY, v.U(22), KUiSub);
    aP.Text(vr.iTl.iX + v.U(56), vr.Center().iY - v.U(10), _L("Vibrate"), KUiFg, v.U(16));
    v.DrawToggle(aP, k.vibToggle.iTl.iX, k.vibToggle.iTl.iY, iA.vibrate);
    // buttons
    if (k.del.Width())
        v.DrawPill(aP, k.del, _L("Delete"), iPress == KEdDelete ? KUiCard2 : KUiCard, KUiErr, v.U(16));
    v.DrawPill(aP, k.save, _L("Save"), iPress == KEdSave ? UiBlend(KUiAcc, 0xFFFFFF, 250) : KUiAcc, KUiOnAcc, v.U(16));
    }

TInt CAlarmEditor::HitAt(const TPoint& aPt, TInt& aArg)
    {
    TLay k;
    Layout(NULL, k);
    aArg = 0;
    if (k.edit.Contains(aPt) || k.time.Contains(aPt)) return KEdTime;
    if (k.toggle.Contains(aPt) || k.status.Contains(aPt)) return KEdToggle;
    for (TInt i = 0; i < 7; i++)
        {
        TRect r = k.days[i];
        r.Grow(iView.U(4), iView.U(8));
        if (r.Contains(aPt)) { aArg = k.dayBit[i]; return KEdDay; }
        }
    if (k.name.Contains(aPt)) return KEdName;
    if (k.sound.Contains(aPt)) return KEdSound;
    if (k.vibrate.Contains(aPt)) return KEdVibrate;
    if (k.del.Width() && k.del.Contains(aPt)) return KEdDelete;
    if (k.save.Contains(aPt)) return KEdSave;
    return KEdNone;
    }

void CAlarmEditor::Touch(TInt aType, const TPoint& aPt, TInt64 /*aT*/)
    {
    TInt arg;
    TInt hit = HitAt(aPt, arg);
    if (aType == ETouchDown) { iPress = hit; iPressArg = arg; iView.Redraw(); return; }
    if (aType == ETouchMove)
        {
        if (hit != iPress || arg != iPressArg) { iPress = KEdNone; iView.Redraw(); }
        return;
        }
    TInt was = iPress;
    iPress = KEdNone;
    iView.Redraw();
    if (hit != was || arg != iPressArg) return;
    switch (hit)
        {
    case KEdTime:
        iView.PickTime(this, iA.id, iA.hh, iA.mm, iA.wake ? _L("Wake up") : _L("Alarm"));
        break;
    case KEdToggle:
        iA.on = !iA.on;
        break;
    case KEdDay:
        iA.days ^= arg;
        break;
    case KEdName:
        {
        TBuf<kLabelCap> lb;
        Utf8(iA.label, lb);
        iView.Push(NewTextPageL(iView, *this, iA.id, _L("Alarm name"), lb));
        break;
        }
    case KEdSound:
        iView.Push(NewSoundPageL(iView, iA));
        break;
    case KEdVibrate:
        if (iA.vibrate && iA.tone[0] == '-' && !iA.tone[1])
            iView.Toast(_L("A silent alarm needs vibration"));
        else
            iA.vibrate = !iA.vibrate;
        break;
    case KEdDelete:
        {
        TInt id = iA.id;
        CClockView& v = iView;
        v.Pop();                        // deletes this page: only locals after this
        v.Clock().DeleteAlarm(id);
        v.Toast(_L("Alarm deleted"));
        return;
        }
    case KEdSave:
        Save();
        return;
    default:
        break;
        }
    }

void CAlarmEditor::Save()
    {
    CClockView& v = iView;
    Alarm* a = findAlarm(v.S(), iA.id);
    if (a)
        {
        a->hh = iA.hh;
        a->mm = iA.mm;
        a->days = iA.days;
        a->on = iA.on;
        Mem::Copy(a->label, iA.label, sizeof(a->label));
        Mem::Copy(a->tone, iA.tone, sizeof(a->tone));
        a->volume = iA.volume;
        a->rising = iA.rising;
        a->vibrate = iA.vibrate;
        v.Clock().AlarmEdited(*a);
        TBuf<96> st;
        if (a->on) { UntilText(v, *a, st); v.Toast(st); }
        else v.Toast(_L("Alarm is off"));
        }
    v.Pop();                            // deletes this page: nothing after this
    }

void CAlarmEditor::TimePicked(TInt /*aId*/, TInt aHh, TInt aMm)
    {
    iA.hh = aHh;
    iA.mm = aMm;
    iA.on = true;
    iView.Redraw();
    }

void CAlarmEditor::TextEntered(TInt /*aId*/, const TDesC& aText)
    {
    UiToUtf8(aText, iA.label, sizeof(iA.label));
    }

// ------------------------------------------------------------------ alarm sound
// ---- shared by the sound page and the song lists
// a song list (RetroYTM's local music): aGroups lists the artists, albums or folders (aBy),
// else songs: all of them (aBy < 0) or those of group aName
CScreen* NewSongsPageL(CClockView& aView, Alarm& aAlarm, TBool aGroups, TInt aBy, const TDesC& aName,
                       const TDesC& aTitle);

TBool ToneIs(const Alarm& aA, const TDesC& aTone)
    {
    TFileName cur;
    Utf8(aA.tone, cur);
    return cur.CompareF(aTone) == 0;
    }

// plays the alarm's sound at its volume (nothing for silent)
void PlayTone(CClockView& v, const Alarm& aA)
    {
    CTones& t = v.Tones();
    TFileName cur;
    Utf8(aA.tone, cur);
    if (cur.Compare(_L("-")) == 0) { t.StopPreview(); return; }
    t.Preview(cur, aA.volume);
    v.StartVolumeKeys();
    }

// a tap on a sound: choose it and play it; a second tap on the one playing stops it
void TapTone(CClockView& v, Alarm& aA, const TDesC& aTone)
    {
    CTones& t = v.Tones();
    if (t.Previewing(aTone)) { t.StopPreview(); return; }
    UiToUtf8(aTone, aA.tone, sizeof(aA.tone));
    PlayTone(v, aA);
    }

// the volume keys: the alarm's volume, heard at once
TBool ToneVolumeKey(CClockView& v, Alarm& aA, TInt aDir)
    {
    aA.volume = Max(1, Min(10, aA.volume + aDir));
    CTones& t = v.Tones();
    if (t.Previewing()) t.SetPreviewVolume(aA.volume);   // heard at once; no sound is started by a key
    return ETrue;
    }

// a row of a sound list: a round button with an icon (pause while it plays), the name, a
// line under it, and on the right a tick (the chosen sound) or an arrow (opens a list)
enum { KRowNone = 0, KRowCheck, KRowChevron };
void SoundRow(TUiPainter& aP, CClockView& v, TInt aW, TInt y, TBool aPressed, TBool aPlaying, TInt aIcon,
              const TDesC& aName, const TDesC& aSub, TInt aRight)
    {
    TRect r(0, y, aW, y + v.U(60));
    if (aPressed) aP.Rect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, KUiCard);
    TInt cy = r.Center().iY;
    aP.Circle(v.U(44), cy, v.U(20), aPlaying ? KUiAcc : KUiCard2);
    aP.Icon(aPlaying ? EIcPause : aIcon, v.U(44), cy, v.U(18), aPlaying ? KUiOnAcc : KUiFg);
    if (aSub.Length())
        {
        aP.TextFit(v.U(80), cy - v.U(20), aName, KUiFg, v.U(16), aW - v.U(140));
        aP.TextFit(v.U(80), cy + v.U(2), aSub, KUiSub, v.U(13), aW - v.U(140));
        }
    else
        aP.TextFit(v.U(80), cy - v.U(10), aName, KUiFg, v.U(16), aW - v.U(140));
    if (aRight == KRowCheck) aP.Icon(EIcCheck, aW - v.U(36), cy, v.U(20), KUiAcc);
    else if (aRight == KRowChevron) aP.Icon(EIcChevron, aW - v.U(36), cy, v.U(16), KUiSub);
    }

// what a song row shows under the title: the artist, else its folder
void SongSub(CTones& t, TInt aIdx, TInt aSkip, TDes& aOut)
    {
    aOut.Zero();
    TPtrC artist = t.Artist(aIdx), album = t.Album(aIdx);
    if (aSkip != CTones::EByArtist && artist.Length()) aOut.Copy(artist.Left(aOut.MaxLength()));
    else if (aSkip != CTones::EByAlbum && album.Length()) aOut.Copy(album.Left(aOut.MaxLength()));
    if (aOut.Length() || aSkip == CTones::EByFolder) return;
    const TDesC& path = t.Path(aIdx);
    TInt end = path.LocateReverse('\\');
    if (end <= 0) return;
    TPtrC dir = path.Left(end);
    TPtrC last = dir.Mid(dir.LocateReverse('\\') + 1);
    if (last.Length() && last.Right(1).Compare(_L(":")) != 0) aOut.Copy(last.Left(aOut.MaxLength()));
    }

// The volume and "gradually increase" stay at the top; the sounds scroll under them.
// Tapping a sound chooses it and plays it at the chosen volume; tapping it again stops it.
class CSoundPage : public CListScreen
    {
public:
    CSoundPage(CClockView& aView, Alarm& aAlarm)
        : CListScreen(aView), iA(aAlarm), iPressed(KHitNone), iShown(EFalse), iSearching(EFalse),
          iClipTop(0), iClipBottom(0x7fffffff), iPanel(EFalse), iPanelPress(0), iNavGen(-1) {}
    ~CSoundPage() { iView.Tones().StopPreview(); }
    void Title(TDes& aOut) const { aOut.Copy(_L("Alarm sound")); }
    TBool Page() const { return ETrue; }
    void Draw(TUiPainter& aP, const TRect& aArea);
    void Touch(TInt aType, const TPoint& aPt, TInt64 aT);
    TBool VolumeKey(TInt aDir);
    TBool WantsVolumeKeys() const { return ETrue; }
    TBool Animate(TInt64 aNow)
        {
        TBool more = CListScreen::Animate(aNow);
        // the preview stops by itself: keep drawing until it has
        TBool p = iView.Tones().Previewing();
        if (p != iShown) { iShown = p; more = ETrue; }
        // the song search adds rows as it finds them
        TBool s = iView.Tones().Searching() || iView.Tones().Tagging();
        if (s != iSearching) { iSearching = s; more = ETrue; }
        if (iView.Tones().Gen() != iNavGen) more = ETrue;
        return more || p;
        }
protected:
    TInt ContentHeight(TInt aW) { TInt hit; return Layout(NULL, aW, 0, NULL, hit); }
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea)
        {
        TInt hit;
        iClipTop = aArea.iTl.iY;
        iClipBottom = aArea.iBr.iY;
        Layout(&aP, aW, aTop, NULL, hit);
        }
    void Pressed(const TPoint& aPt)
        {
        TInt hit;
        Layout(NULL, iArea.Width(), 0, &aPt, hit);
        iPressed = hit;
        }
    void Tap(const TPoint& aPt);
private:
    enum { KHitNone = -9, KHitSilent = -3, KHitSound = -100,       // KHitSound - n: built-in sound n
           KHitNav = -50 };                                         // KHitNav - k: All songs, Artists, Albums, Folders
    void NavCounts();
    enum { KPanelSlider = 1, KPanelRising };
    struct TPanel { TRect box, track, slider, rising, toggle; };
    void PanelLayout(const TRect& aArea, TPanel& k) const;
    void DrawPanel(TUiPainter& aP, const TPanel& k);
    void SetVolumeAt(TInt aX, const TPanel& k);
    // draws (aP) or finds the row at aHit (content coordinates): a tone index, KHitSound - n,
    // KHitSilent
    TInt Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aOut);
    TBool Visible(TUiPainter* aP, TInt y) const { return aP && y + iView.U(60) > iClipTop && y < iClipBottom; }
    void ToneFor(TInt aHit, TDes& aTone) const;
    TInt Section(TUiPainter* aP, TInt y, const TDesC& aTitle);
    void ToneRow(TUiPainter* aP, TInt aW, TInt y, TInt aHitId, const TDesC& aTone, const TDesC& aName, TInt aIcon,
                 const TDesC& aSub = KNullDesC);
    void Choose(const TDesC& aTone);
    TBool Chosen(const TDesC& aTone) const;
    void PlayChosen();
    Alarm& iA;
    TInt iPressed;
    TBool iShown;
    TBool iSearching;
    TInt iClipTop, iClipBottom; // the list's area on the screen, while drawing
    TRect iFull;                // the page's area (the panel, then the list)
    TBool iPanel;               // the finger went down on the panel
    TInt iPanelPress;
    TInt iNavGen;               // the songs' counts below are for this CTones::Gen()
    TInt iNav[4];               // songs, artists, albums, folders
    TInt64 iNavAt;
    };

// how many songs, artists, albums and folders (again when the songs change, at most once a second)
void CSoundPage::NavCounts()
    {
    CTones& t = iView.Tones();
    if (t.Gen() == iNavGen) return;
    TInt64 now = iView.Now();
    if (iNavGen >= 0 && now - iNavAt < 1000000) return;
    iNavGen = t.Gen();
    iNavAt = now;
    iNav[0] = t.Songs();
    for (TInt k = 0; k < 3; k++)
        {
        RPointerArray<HBufC> names;
        RArray<TInt> counts;
        t.Groups((CTones::TGroup)k, names, counts);
        iNav[k + 1] = names.Count();
        names.ResetAndDestroy();
        counts.Close();
        }
    }

TBool CSoundPage::VolumeKey(TInt aDir)
    {
    return ToneVolumeKey(iView, iA, aDir);
    }

void CSoundPage::PanelLayout(const TRect& aArea, TPanel& k) const
    {
    CClockView& v = iView;
    TInt w = aArea.Width();
    TInt y = aArea.iTl.iY;
    k.box.SetRect(0, y, w, y + v.U(132));
    k.slider.SetRect(0, y + v.U(30), w, y + v.U(76));
    k.track.SetRect(v.U(64), y + v.U(52), w - v.U(36), y + v.U(54));
    k.rising.SetRect(0, y + v.U(78), w, y + v.U(126));
    k.toggle = v.ToggleRect(w - v.U(76), y + v.U(86));
    }

void CSoundPage::DrawPanel(TUiPainter& aP, const TPanel& k)
    {
    CClockView& v = iView;
    TInt w = k.box.Width();
    TInt y = k.box.iTl.iY;
    aP.Text(v.U(24), y + v.U(10), _L("Volume"), KUiAcc, v.U(14), ETrue);
    TBuf<8> num;
    num.AppendNum(iA.volume);
    aP.TextRight(w - v.U(24), y + v.U(10), num, KUiSub, v.U(14), ETrue);
    // speaker, track, knob
    TInt cy = k.track.Center().iY;
    aP.Icon(EIcBell, v.U(36), cy, v.U(20), KUiSub);
    TInt x1 = k.track.iTl.iX, x2 = k.track.iBr.iX;
    TInt kx = x1 + (x2 - x1) * (iA.volume - 1) / 9;
    aP.RRect(x1, cy - v.U(3), x2, cy + v.U(3), v.U(3), KUiCard2);
    aP.RRect(x1, cy - v.U(3), kx, cy + v.U(3), v.U(3), KUiAcc);
    aP.Circle(kx, cy, iPanelPress == KPanelSlider ? v.U(13) : v.U(11), KUiAcc);
    // rising volume
    if (iPanelPress == KPanelRising)
        aP.Rect(0, k.rising.iTl.iY, w, k.rising.iBr.iY, KUiCard);
    aP.TextFit(v.U(24), k.rising.Center().iY - v.U(10), _L("Gradually increase volume"), KUiFg, v.U(16), k.toggle.iTl.iX - v.U(36));
    v.DrawToggle(aP, k.toggle.iTl.iX, k.toggle.iTl.iY, iA.rising);
    aP.Rect(0, k.box.iBr.iY - v.U(1), w, k.box.iBr.iY, KUiLine);
    }

void CSoundPage::Draw(TUiPainter& aP, const TRect& aArea)
    {
    iFull = aArea;
    TPanel k;
    PanelLayout(aArea, k);
    DrawPanel(aP, k);
    TRect list(aArea.iTl.iX, k.box.iBr.iY, aArea.iBr.iX, aArea.iBr.iY);
    CListScreen::Draw(aP, list);
    }

void CSoundPage::SetVolumeAt(TInt aX, const TPanel& k)
    {
    TInt x1 = k.track.iTl.iX, x2 = k.track.iBr.iX;
    TInt v = 1 + ((aX - x1) * 9 + (x2 - x1) / 2) / Max(1, x2 - x1);
    iA.volume = Max(1, Min(10, v));
    }

void CSoundPage::Touch(TInt aType, const TPoint& aPt, TInt64 aT)
    {
    TPanel k;
    PanelLayout(iFull, k);
    if (aType == ETouchDown) iPanel = k.box.Contains(aPt);
    if (!iPanel) { CListScreen::Touch(aType, aPt, aT); return; }
    if (aType == ETouchDown)
        {
        iPanelPress = k.slider.Contains(aPt) ? KPanelSlider : (k.rising.Contains(aPt) ? KPanelRising : 0);
        if (iPanelPress == KPanelSlider)
            {
            iView.Tones().StopPreview();
            SetVolumeAt(aPt.iX, k);
            }
        }
    else if (aType == ETouchMove)
        {
        if (iPanelPress == KPanelSlider) SetVolumeAt(aPt.iX, k);
        else if (iPanelPress == KPanelRising && !k.rising.Contains(aPt)) iPanelPress = 0;
        }
    else
        {
        if (iPanelPress == KPanelSlider)
            {
            SetVolumeAt(aPt.iX, k);
            PlayChosen();                   // hear the new volume
            }
        else if (iPanelPress == KPanelRising && k.rising.Contains(aPt))
            iA.rising = !iA.rising;
        iPanelPress = 0;
        iPanel = EFalse;
        }
    iView.Redraw();
    }

TInt CSoundPage::Section(TUiPainter* aP, TInt y, const TDesC& aTitle)
    {
    if (aP) aP->Text(iView.U(24), y + iView.U(14), aTitle, KUiAcc, iView.U(14), ETrue);
    return y + iView.U(44);
    }

TBool CSoundPage::Chosen(const TDesC& aTone) const
    {
    TFileName cur;
    Utf8(iA.tone, cur);
    return cur.CompareF(aTone) == 0;
    }

void CSoundPage::ToneRow(TUiPainter* aP, TInt aW, TInt y, TInt aHitId, const TDesC& aTone, const TDesC& aName, TInt aIcon,
                         const TDesC& aSub)
    {
    if (!aP) return;
    CClockView& v = iView;
    TInt pressed = iPressY >= 0 ? iPressed : KHitNone;
    TRect r(0, y, aW, y + v.U(60));
    if (pressed == aHitId) aP->Rect(r.iTl.iX, r.iTl.iY, r.iBr.iX, r.iBr.iY, KUiCard);
    TInt cy = r.Center().iY;
    TBool on = aHitId != KHitSilent && v.Tones().Previewing(aTone);
    aP->Circle(v.U(44), cy, v.U(20), on ? KUiAcc : KUiCard2);
    aP->Icon(on ? EIcPause : aIcon, v.U(44), cy, v.U(18), on ? KUiOnAcc : KUiFg);
    if (aSub.Length())
        {
        aP->TextFit(v.U(80), cy - v.U(20), aName, KUiFg, v.U(16), aW - v.U(140));
        aP->TextFit(v.U(80), cy + v.U(2), aSub, KUiSub, v.U(13), aW - v.U(140));
        }
    else
        aP->TextFit(v.U(80), cy - v.U(10), aName, KUiFg, v.U(16), aW - v.U(140));
    if (Chosen(aTone)) aP->Icon(EIcCheck, aW - v.U(36), cy, v.U(20), KUiAcc);
    }

TInt CSoundPage::Layout(TUiPainter* aP, TInt aW, TInt aTop, const TPoint* aHit, TInt& aOut)
    {
    CClockView& v = iView;
    CTones& t = v.Tones();
    aOut = KHitNone;
    TInt rh = v.U(60);
    TInt y = aTop + v.U(4);
    // RetroClock's own sounds (built into the app), then silent
    y = Section(aP, y, _L("RetroClock sounds"));
    for (TInt n = 0; n < gl::kSoundCount; n++)
        {
        if (Visible(aP, y))
            {
            TBuf<40> tone, name;
            UiUtf8(gl::soundTone(n), tone);
            UiUtf8(gl::soundName(n), name);
            ToneRow(aP, aW, y, KHitSound - n, tone, name, EIcBell);
            }
        if (aHit && aHit->iY >= y - aTop && aHit->iY < y - aTop + rh) aOut = KHitSound - n;
        y += rh;
        }
    if (Visible(aP, y)) ToneRow(aP, aW, y, KHitSilent, _L("-"), _L("Silent (vibrate only)"), EIcVibrate);
    if (aHit && aHit->iY >= y - aTop && aHit->iY < y - aTop + rh) aOut = KHitSilent;
    y += rh + v.U(8);
    // songs: the one chosen, then the lists (as RetroYTM's local music)
    NavCounts();
    TBuf<40> st(_L("Songs on this phone"));
    y = Section(aP, y, st);
    TFileName cur;
    Utf8(iA.tone, cur);
    for (TInt i = 0; i < t.Count(); i++)
        {
        if (t.Kind(i) != CTones::ESong || t.Path(i).CompareF(cur) != 0) continue;
        if (Visible(aP, y))
            {
            TBuf<KMaxFileName> nm;
            TBuf<80> sub;
            t.Name(i, nm);
            SongSub(t, i, -1, sub);
            SoundRow(*aP, v, aW, y, iPressY >= 0 && iPressed == i, t.Previewing(t.Path(i)), EIcMusic, nm, sub, KRowCheck);
            }
        if (aHit && aHit->iY >= y - aTop && aHit->iY < y - aTop + rh) aOut = i;
        y += rh;
        break;
        }
    static const TInt KNavIcon[4] = { EIcMusic, EIcPerson, EIcAlbum, EIcFolder };
    for (TInt k = 0; k < 4; k++)
        {
        if (Visible(aP, y))
            {
            _LIT(KN0, "All songs"); _LIT(KN1, "Artists"); _LIT(KN2, "Albums"); _LIT(KN3, "Folders");
            const TDesC* names[4] = { &KN0, &KN1, &KN2, &KN3 };
            _LIT(KU0, " songs"); _LIT(KU1, " artists"); _LIT(KU2, " albums"); _LIT(KU3, " folders");
            const TDesC* units[4] = { &KU0, &KU1, &KU2, &KU3 };
            TBuf<40> sub;
            sub.AppendNum(iNav[k]);
            sub.Append(*units[k]);
            if (iNav[k] == 1) sub.SetLength(sub.Length() - 1);     // "1 song"
            SoundRow(*aP, v, aW, y, iPressY >= 0 && iPressed == KHitNav - k, EFalse, KNavIcon[k], *names[k], sub, KRowChevron);
            }
        if (aHit && aHit->iY >= y - aTop && aHit->iY < y - aTop + rh) aOut = KHitNav - k;
        y += rh;
        }
    if (t.Searching() || t.Tagging() || !iNav[0])
        {
        if (aP) aP->Text(v.U(24), y + v.U(8), t.Searching() ? _L("Looking for songs on the phone...")
                                     : (t.Tagging() ? _L("Reading artists and albums...") : _L("No songs found on the phone")),
                         KUiDim, v.U(15));
        y += v.U(44);
        }
    y += v.U(8);
    // your sounds, the phone's sounds
    for (TInt pass = 0; pass < 2; pass++)
        {
        CTones::TKind kind = pass == 0 ? CTones::EYours : CTones::EPhone;
        TInt count = 0;
        for (TInt i = 0; i < t.Count(); i++) if (t.Kind(i) == kind) count++;
        if (!count) continue;
        y = Section(aP, y, kind == CTones::EYours ? _L("Your sounds") : _L("Phone sounds"));
        for (TInt i = 0; i < t.Count(); i++)
            {
            if (t.Kind(i) != kind) continue;
            if (Visible(aP, y))
                {
                TBuf<KMaxFileName> nm;
                t.Name(i, nm);
                ToneRow(aP, aW, y, i, t.Path(i), nm, EIcBell);
                }
            if (aHit && aHit->iY >= y - aTop && aHit->iY < y - aTop + rh) aOut = i;
            y += rh;
            }
        y += v.U(8);
        }
    return y - aTop + v.U(24);
    }

void CSoundPage::ToneFor(TInt aHit, TDes& aTone) const
    {
    aTone.Zero();
    if (aHit <= KHitNav && aHit > KHitNav - 4) return;
    if (aHit == KHitSilent) aTone.Copy(_L("-"));
    else if (aHit <= KHitSound) UiUtf8(gl::soundTone(KHitSound - aHit), aTone);
    else aTone.Copy(iView.Tones().Path(aHit));
    }

void CSoundPage::Choose(const TDesC& aTone)
    {
    UiToUtf8(aTone, iA.tone, sizeof(iA.tone));
    }

void CSoundPage::PlayChosen()
    {
    PlayTone(iView, iA);
    }

void CSoundPage::Tap(const TPoint& aPt)
    {
    TInt hit;
    Layout(NULL, iArea.Width(), 0, &aPt, hit);
    iPressed = KHitNone;
    CTones& t = iView.Tones();
    if (hit == KHitNone) { iView.Redraw(); return; }
    if (hit <= KHitNav && hit > KHitNav - 4)
        {
        // a song list
        TInt k = KHitNav - hit;
        _LIT(KN0, "All songs"); _LIT(KN1, "Artists"); _LIT(KN2, "Albums"); _LIT(KN3, "Folders");
        const TDesC* names[4] = { &KN0, &KN1, &KN2, &KN3 };
        CScreen* page = NULL;
        TRAPD(err, page = NewSongsPageL(iView, iA, k > 0, k - 1, KNullDesC, *names[k]));
        if (err == KErrNone) iView.Push(page);
        iView.Redraw();
        return;
        }
    TFileName tone;
    ToneFor(hit, tone);
    if (hit != KHitSilent && t.Previewing(tone))
        t.StopPreview();                // a second tap stops it
    else
        {
        Choose(tone);
        PlayChosen();
        if (hit == KHitSilent)
            {
            iA.vibrate = ETrue;
            iView.Toast(_L("This alarm will only vibrate"));
            }
        }
    iView.Redraw();
    }

// A song list, as RetroYTM's local music: the artists, albums or folders (a tap opens that
// group's songs), or songs (a tap chooses one for the alarm and plays it, a second tap stops it).
// The lists fill in while the songs are found and their tags are read.
class CSongsPage : public CListScreen
    {
public:
    CSongsPage(CClockView& aView, Alarm& aAlarm, TBool aGroups, TInt aBy)
        : CListScreen(aView), iA(aAlarm), iGroups(aGroups), iBy(aBy), iGen(-1), iPressed(-1), iShown(EFalse) {}
    ~CSongsPage()
        {
        iNames.ResetAndDestroy();
        iCounts.Close();
        iSongs.Close();
        iView.Tones().StopPreview();
        }
    void SetL(const TDesC& aName, const TDesC& aTitle)
        {
        iName.Copy(aName.Left(iName.MaxLength()));
        iTitle.Copy(aTitle.Left(iTitle.MaxLength()));
        }
    void Title(TDes& aOut) const { aOut.Copy(iTitle.Left(aOut.MaxLength())); }
    TBool Page() const { return ETrue; }
    TBool VolumeKey(TInt aDir) { return ToneVolumeKey(iView, iA, aDir); }
    TBool WantsVolumeKeys() const { return ETrue; }
    TBool Animate(TInt64 aNow)
        {
        TBool more = CListScreen::Animate(aNow);
        TBool p = iView.Tones().Previewing();
        if (p != iShown) { iShown = p; more = ETrue; }
        if (iView.Tones().Gen() != iGen) more = ETrue;
        return more || p;
        }
protected:
    TInt ContentHeight(TInt /*aW*/)
        {
        Update();
        TInt n = iGroups ? iNames.Count() : iSongs.Count();
        return iView.U(8) + n * iView.U(60) + iView.U(60);
        }
    void DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea);
    void Pressed(const TPoint& aPt) { iPressed = RowAt(aPt); }
    void Tap(const TPoint& aPt);
private:
    void Update();
    TInt RowAt(const TPoint& aPt) const
        {
        TInt r = (aPt.iY - iView.U(8)) / iView.U(60);
        TInt n = iGroups ? iNames.Count() : iSongs.Count();
        return aPt.iY >= iView.U(8) && r < n ? r : -1;
        }
    Alarm& iA;
    TBool iGroups;
    TInt iBy;                   // CTones::TGroup; songs of every group: -1
    TFileName iName;            // the group whose songs these are
    TBuf<64> iTitle;
    RPointerArray<HBufC> iNames;    // the groups
    RArray<TInt> iCounts;
    RArray<TInt> iSongs;            // the songs (CTones indexes)
    TInt iGen;
    TInt64 iAt;
    TInt iPressed;
    TBool iShown;
    };

// the list again when the songs change (at most once a second while they are being read)
void CSongsPage::Update()
    {
    CTones& t = iView.Tones();
    if (t.Gen() == iGen) return;
    TInt64 now = iView.Now();
    if (iGen >= 0 && now - iAt < 1000000) return;
    iGen = t.Gen();
    iAt = now;
    iNames.ResetAndDestroy();
    iCounts.Reset();
    iSongs.Reset();
    if (iGroups) t.Groups((CTones::TGroup)iBy, iNames, iCounts);
    else t.SongList(iSongs, iBy, iName);
    }

void CSongsPage::DrawList(TUiPainter& aP, TInt aW, TInt aTop, const TRect& aArea)
    {
    Update();
    CClockView& v = iView;
    CTones& t = v.Tones();
    TInt rh = v.U(60);
    TInt y = aTop + v.U(8);
    TInt n = iGroups ? iNames.Count() : iSongs.Count();
    // only the rows on screen
    TInt first = Max(0, (aArea.iTl.iY - y) / rh);
    for (TInt r = first; r < n; r++)
        {
        TInt ry = y + r * rh;
        if (ry > aArea.iBr.iY) break;
        TBool pressed = iPressY >= 0 && iPressed == r;
        if (iGroups)
            {
            const TDesC& g = *iNames[r];
            TPtrC name(g);
            TBuf<80> sub;
            sub.AppendNum(iCounts[r]);
            sub.Append(iCounts[r] == 1 ? _L(" song") : _L(" songs"));
            if (iBy == CTones::EByFolder)
                {
                // "Coldplay", under it "3 songs  E:\Music"
                TPtrC dir = g.Left(Max(0, g.Length() - 1));
                TInt cut = dir.LocateReverse('\\');
                if (cut >= 0 && dir.Length() > 2)
                    {
                    name.Set(dir.Mid(cut + 1));
                    sub.Append(_L("  \x2022  "));
                    sub.Append(dir.Left(Min(cut, sub.MaxLength() - sub.Length())));
                    }
                }
            static const TInt KIcon[3] = { EIcPerson, EIcAlbum, EIcFolder };
            SoundRow(aP, v, aW, ry, pressed, EFalse, KIcon[iBy], name, sub, KRowChevron);
            }
        else
            {
            TInt i = iSongs[r];
            TBuf<KMaxFileName> nm;
            TBuf<80> sub;
            t.Name(i, nm);
            SongSub(t, i, iBy, sub);
            SoundRow(aP, v, aW, ry, pressed, t.Previewing(t.Path(i)), EIcMusic, nm, sub,
                     ToneIs(iA, t.Path(i)) ? KRowCheck : KRowNone);
            }
        }
    TInt ey = y + n * rh;
    if (t.Searching() || t.Tagging() || !n)
        aP.Text(v.U(24), ey + v.U(16), t.Searching() ? _L("Looking for songs on the phone...")
                         : (t.Tagging() ? _L("Reading artists and albums...") : _L("No songs found on the phone")),
                KUiDim, v.U(15));
    }

void CSongsPage::Tap(const TPoint& aPt)
    {
    TInt r = RowAt(aPt);
    iPressed = -1;
    if (r < 0) { iView.Redraw(); return; }
    if (iGroups)
        {
        TFileName name;
        name.Copy(iNames[r]->Left(name.MaxLength()));
        TBuf<64> title;
        if (iBy == CTones::EByFolder)
            {
            TPtrC dir = name.Left(Max(0, name.Length() - 1));
            title.Copy(dir.Mid(dir.LocateReverse('\\') + 1).Left(title.MaxLength()));
            if (!title.Length()) title.Copy(name.Left(title.MaxLength()));
            }
        else
            title.Copy(name.Left(title.MaxLength()));
        CScreen* page = NULL;
        TRAPD(err, page = NewSongsPageL(iView, iA, EFalse, iBy, name, title));
        if (err == KErrNone) iView.Push(page);
        }
    else
        TapTone(iView, iA, iView.Tones().Path(iSongs[r]));
    iView.Redraw();
    }

CScreen* NewSongsPageL(CClockView& aView, Alarm& aAlarm, TBool aGroups, TInt aBy, const TDesC& aName,
                       const TDesC& aTitle)
    {
    CSongsPage* p = new (ELeave) CSongsPage(aView, aAlarm, aGroups, aBy);
    p->SetL(aName, aTitle);
    return p;
    }

} // namespace

CScreen* NewAlarmEditorL(CClockView& aView, TInt aAlarmId, TBool aNew)
    {
    Alarm* a = findAlarm(aView.S(), aAlarmId);
    if (!a) User::Leave(KErrNotFound);
    return new (ELeave) CAlarmEditor(aView, *a, aNew);
    }

CScreen* NewSoundPageL(CClockView& aView, Alarm& aAlarm)
    {
    aView.Tones().Refresh();
    return new (ELeave) CSoundPage(aView, aAlarm);
    }
