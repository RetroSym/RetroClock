// screens: the five tab roots and the pages, made by the view.
#ifndef RC_SCREENS_H
#define RC_SCREENS_H
#include "clockview.h"
#include "../core/vfont.h"

CScreen* NewAlarmsL(CClockView& aView);
CScreen* NewWorldL(CClockView& aView);
CScreen* NewTimersL(CClockView& aView);
CScreen* NewStopwatchL(CClockView& aView);
CScreen* NewBedtimeL(CClockView& aView);
CScreen* NewSettingsL(CClockView& aView);
// a text page with the keyboard: answers aOwner->TextEntered via MTextOwner
class MTextOwner
    {
public:
    virtual void TextEntered(TInt aId, const TDesC& aText) = 0;
    };
CScreen* NewTextPageL(CClockView& aView, MTextOwner& aOwner, TInt aId, const TDesC& aTitle, const TDesC& aText);
CScreen* NewCitySearchL(CClockView& aView);
// the alarm editor (aNew: just added by +), the sound page that edits its copy of the
// alarm, and the full-screen page of a ringing alarm
CScreen* NewAlarmEditorL(CClockView& aView, TInt aAlarmId, TBool aNew);
CScreen* NewSoundPageL(CClockView& aView, gl::Alarm& aAlarm);
CScreen* NewRingPageL(CClockView& aView, TInt aAlarmId);

// shared text helpers: core text (UTF-8) into a descriptor
void Utf8(const char* aText, TDes& aOut);
#endif
