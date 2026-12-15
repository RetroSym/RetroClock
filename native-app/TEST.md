# Checks on the phone (Nokia 808, Belle)

Look and feel
- Every screen: no jagged edges on round cards, toggles, the + button, rings and the big digits.
- Tab bar: five tabs, the chosen one has a pill; switching is instant.
- Scrolling long lists (alarms, cities, city search, laps) is smooth.

Alarms
- New alarm with + and the dial: a toast says how long until it rings; it shows in the phone's
  own Clock app too.
- Close RetroClock: the alarm still rings at the right minute, with the phone's alarm screen and snooze.
- Repeating days (open a card, tap the day circles, Save): rings on those days only.
- Set the phone to the Silent profile, set an alarm a minute ahead, close RetroClock:
  it rings with the alarm tone, getting louder, not just a note on the screen (0.1.2).
- Alarms made before 0.1.2 ring with sound too after RetroClock is opened once.
- Tap an alarm card: the edit page opens (time, Edit, on/off, days, Alarm name, Sound,
  Delete, Save). Back without Save changes nothing.
- Time picker: the keyboard icon switches to typed Hour and Minute with a keypad;
  the clock icon switches back; AM/PM and OK work in both.
- Alarm sound page: tapping a sound plays it for a few seconds; if the phone lets
  RetroClock change the tone it gets a check, otherwise Open Clock settings opens the
  phone's Clock settings, where the alarm tone can be chosen.
- Switch an alarm off in the phone's Clock app: RetroClock shows it off next time it is opened.
- Change the phone's time zone or clock: alarms still ring at the same wall-clock time.

World clock
- Add Kolkata, London, New York, Sydney: names, "ahead/behind" texts and times match the phone.

Timers
- Keypad: type 1 3 0 → 1m 30s; the chips set 1, 5, 10, 15 minutes.
- Timer rings with a chime and vibration (Settings can turn vibration off), the app comes to the front.
- Start a 1 minute timer and close the app: the phone's alarm rings within a minute after it ends.
- Tap the ring to start / pause; +1:00 and Reset under it, X deletes, tap the name for a label.

Stopwatch
- Runs smoothly with hundredths; laps show as cards, oldest first; Reset clears.
- Leave it running and close the app: reopening shows the right time.

Bedtime
- Bedtime and wake-up times from the dial; sleep length text is right.
- Bedtime reminder rings (as "Time for bed") at the chosen minutes before bedtime on the chosen days.

# Screen previews on a PC

tests/preview draws the real screen code (clockview.cpp, scr_*.cpp, ui_gfx.cpp...) on a PC
through a small host copy of the Symbian APIs (tests/preview/inc), with FreeType for the text
(Liberation Sans stands in for the phone's font, so text widths are close, not exact).

    sh tests/preview/build.sh                       # makes /tmp/rc-preview (needs libfreetype)
    /tmp/rc-preview OUTDIR demo shot alarms tab 1 shot world tab 2 tap 300 540 shot keypad

Commands: demo (sample alarms, cities, timers, laps), tab N, tap X Y, drag X1 Y1 X2 Y2,
wait MS, h24, shot NAME (writes NAME.ppm, 360 x 640). State is saved in $PREVIEW_FS
(default /tmp/preview_fs); delete it for a fresh start.
