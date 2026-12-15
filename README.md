# RetroClock

A clock app for the Nokia 808 PureView (Symbian Belle), in the style of a modern phone clock:
alarms, world clock, timers, stopwatch and bedtime, on a dark theme with smooth
(anti-aliased) shapes and its own stroked digits. Version 0.2.1.

## Features

- **Alarms** that RetroClock rings itself: a full-screen ring page with the time, a pulsing
  bell, and Snooze and Stop. The keylock turns off while an alarm rings.
- **Your own sound for each alarm:** Chime, Silent (vibrate only), your own sounds from the
  phone and memory card, and the phone's built-in tones. Tap a sound to hear it, tap again to
  stop. Each alarm has its own volume (1 to 10), an optional rising volume, and vibrate on or off.
- Repeat days, labels, and a snooze you can dismiss early from the alarm card.
- Settings for snooze length, how long an alarm rings before it stops by itself, a backup
  reminder, timer vibration and 12 or 24 hour time.
- **World clock** with its own table of 246 cities and 2026 daylight-saving rules.
- **Timers** that ring in the app with a chime and vibration, with a backup alarm in case the
  app is closed.
- **Stopwatch** with laps, and a **Bedtime** page.

## Install

1. Copy `RetroClock-0.2.1.sis` to the phone, for example to `E:\Install\`.
2. Open it in the file manager and install it to the memory card. It is self-signed and needs
   only ReadUserData and WriteUserData, which a self-signed install may use.
3. Open RetroClock from the menu.

Version 0.2.1 has new app IDs (0xE7A3D50C, helper 0xE7A3D50D), because the earlier ones were
already used by another app. The phone treats it as a new app, so it can't read the settings
of 0.2.0 or older. When updating from those:

1. Open the old RetroClock and switch all its alarms off, so nothing is left in the phone's
   alarm service.
2. Remove the old RetroClock (Settings > Application manager).
3. Install 0.2.1 and set your alarms again.

## How alarms ring

Each alarm is saved in the phone's alarm service in RetroClock's own category, set so that the
phone shows nothing for it. When it is due, the alarm service wakes RetroClock, which rings it
with your sound and volume. A small helper program (`retroclockalarm.exe`, installed with the
app) opens RetroClock if it is closed.

## Known issues

- **After the phone restarts, open RetroClock once.** A self-signed app can't start itself at
  boot, so until you open it, alarms ring as a plain reminder note from the phone a minute
  late (Settings > Backup reminder, on by default).
- An alarm can't switch a powered-off phone on.
- If two alarms are set for the same minute, only the first rings.
- Not yet confirmed on the phone: whether sounds play in the Silent profile.

## Source

`native-app/` holds the code: `core/` is portable C++ with PC tests (`tests/run.sh`),
`symbian/` is the S60 3.2 (Belle) UI, and `tests/preview/` renders the real UI on a PC.
See `native-app/BUILD.md` for building and `native-app/TEST.md` for what to check on the phone.

## License

MIT, see [LICENSE](LICENSE).
