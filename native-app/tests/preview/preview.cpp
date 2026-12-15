// preview: draws RetroClock's real screens on a PC (see hsym.h). Usage:
//   preview OUTDIR cmd... where cmd is: tab N | tap X Y | drag X1 Y1 X2 Y2 | wait MS |
//   vol +1/-1 (a volume key) | shot NAME | h24 | demo (sample alarms, cities, timers, laps)
#include "hgfx.h"
#define private public
#define protected public
#include "clockview.h"
#include "clockmodel.h"
#undef private
#undef protected
#include "../core/clock.h"
#include "../core/zones.h"
#include <stdio.h>
#include <string>
extern TInt64 gHostMonoUs; extern TInt gHostScreenW, gHostScreenH;

static void Advance(TInt64 us) { gHostMonoUs += us; gHostNowUtcUs += us; }
static void Settle(CClockView* v) { for (TInt i = 0; i < 90; i++) { Advance(16667); v->Frame(); } v->iDirty = ETrue; v->Frame(); }
static void Shot(CClockView* v, const std::string& path)
    {
    v->Render();
    CFbsBitmap* b = v->iBack->Bitmap();
    TSize s = b->SizeInPixels();
    FILE* f = fopen(path.c_str(), "wb");
    fprintf(f, "P6\n%d %d\n255\n", s.iWidth, s.iHeight);
    for (TInt i = 0; i < s.iWidth * s.iHeight; i++) { TUint32 p = b->DataAddress()[i]; fputc((p >> 16) & 255, f); fputc((p >> 8) & 255, f); fputc(p & 255, f); }
    fclose(f);
    }
static void Pointer(CClockView* v, TPointerEvent::TType t, TInt x, TInt y)
    {
    TPointerEvent e; memset(&e, 0, sizeof e); e.iType = t; e.iPosition = TPoint(x, y);
    v->HandlePointerEventL(e);
    }
static void Demo(gl::ClockState& s, TInt64 nowUtcMs)
    {
    gl::Alarm* w = gl::wakeAlarm(s); if (w) { w->on = true; }
    gl::Alarm* a = gl::addAlarm(s, 7, 30); a->on = true; a->days = 0x1F; strcpy(a->label, "Gym");
    a = gl::addAlarm(s, 9, 0); a->on = false;
    a = gl::addAlarm(s, 13, 45); a->on = true; a->days = 0x60; strcpy(a->label, "Call home");
    const char* c[] = { "London", "New York", "Tokyo", "Dubai" };
    for (int i = 0; i < 4; i++) { int k; if (gl::searchCities(c[i], &k, 1) > 0) gl::addCity(s, k); }
    gl::Timer* t = gl::addTimer(s, 5 * 60000); gl::timerStart(*t, nowUtcMs - 72000);
    t = gl::addTimer(s, 15 * 60000); strcpy(t->label, "Tea");
    gl::swStart(s.sw, nowUtcMs - 95300); gl::swLap(s.sw, nowUtcMs - 60000); gl::swLap(s.sw, nowUtcMs - 21000);
    s.bed.hh = 22; s.bed.mm = 30;
    }

int main(int argc, char** argv)
    {
    gHostScreenW = getenv("PREVIEW_W") ? atoi(getenv("PREVIEW_W")) : 360;
    gHostScreenH = getenv("PREVIEW_H") ? atoi(getenv("PREVIEW_H")) : 640;
    // Mon 14 Dec 2026, 20:10:07 in India (UTC+5:30)
    gHostNowUtcUs = (TInt64)1797262807 * 1000000;
    std::string out = argc > 1 ? argv[1] : ".";
    RFs fs;
    CClockView* v = NULL;
    try { v = CClockView::NewL(fs); } catch (...) { fprintf(stderr, "NewL left\n"); return 1; }
    Settle(v);
    for (int i = 2; i < argc; i++)
        {
        std::string c = argv[i];
        if (c == "demo") { Demo(v->S(), v->iClock->NowUtcMs()); v->ClockChanged(); for (TInt k = 0; k < 5; k++) v->iRoots[k]->ClockChanged(); }
        else if (c == "h24") v->S().h24 = true;
        else if (c == "ring") { v->AlarmRinging(v->S().alarms[atoi(argv[++i])].id); Settle(v); }
        else if (c == "snz") { gl::Alarm& a = v->S().alarms[atoi(argv[++i])]; TInt64 t = v->iClock->NowLocal() + 60 * atoi(argv[++i]); a.snoozeUntil = t - t % 60; v->ClockChanged(); }
        else if (c == "vol") { v->VolumeKey(atoi(argv[++i])); Settle(v); }
        else if (c == "tab") { v->SetTab(atoi(argv[++i])); Settle(v); }
        else if (c == "tap") { int x = atoi(argv[++i]), y = atoi(argv[++i]); Pointer(v, TPointerEvent::EButton1Down, x, y); Advance(80000); Pointer(v, TPointerEvent::EButton1Up, x, y); Settle(v); }
        else if (c == "drag") { int x1 = atoi(argv[++i]), y1 = atoi(argv[++i]), x2 = atoi(argv[++i]), y2 = atoi(argv[++i]);
            Pointer(v, TPointerEvent::EButton1Down, x1, y1); for (int k = 1; k <= 10; k++) { Advance(16667); Pointer(v, TPointerEvent::EDrag, x1 + (x2 - x1) * k / 10, y1 + (y2 - y1) * k / 10); } Pointer(v, TPointerEvent::EButton1Up, x2, y2); }
        else if (c == "wait") { TInt64 ms = atoi(argv[++i]); for (TInt64 k = 0; k < ms; k += 16) { Advance(16000); v->Frame(); } }
        else if (c == "shot") { Settle(v); Shot(v, out + "/" + argv[++i] + ".ppm"); }
        }
    return 0;
    }
