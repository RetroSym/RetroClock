# RetroClock

A clock app for the Nokia 808 PureView (Symbian Belle), in the style of a modern phone clock:
alarms, world clock, timers, stopwatch and bedtime, on a dark theme with smooth
(anti-aliased) shapes and its own stroked digits. Version 0.2.6.

## Features

- **Alarms** that RetroClock rings itself: a full-screen ring page with the time, a pulsing
  bell, and Snooze and Stop. The keylock turns off while an alarm rings.
- **A sound for each alarm:** six sounds that come with the app (Chime, Bell, Digital, Beacon,
  Marimba and Birds), Silent (vibrate only), the songs on the phone and memory card, your own
  sounds from Sounds\Digital, and the phone's built-in tones. Songs are found by themselves
  and listed as in RetroYTM: All songs, Artists, Albums and Folders, by their own title, artist
  and album tags (MP3 and M4A). Tap a sound to hear it, tap again to stop. Each alarm has its
  own volume (1 to 10), an optional rising volume, and vibrate on or off.
- **The volume keys** set the alarm's volume on its sound page and in the alarm editor, and
  make a ringing alarm or timer louder or quieter.
- The current time shows small at the top of every tab and page, since the phone's status bar
  is hidden inside the app.
- Repeat days, labels, and a snooze you can dismiss early from the alarm card.
- Settings for snooze length, how long an alarm rings before it stops by itself, a backup
  reminder, timer vibration and 12 or 24 hour time.
- **World clock** with its own table of 246 cities and 2026 daylight-saving rules.
- **Timers** that ring with a chime and vibration, on time even when RetroClock is closed.
- **Stopwatch** with laps, and a **Bedtime** page.

## Install

1. Copy `RetroClock-0.2.6.sis` to the phone, for example to `E:\Install\`.
2. Open it in the file manager and install it to the memory card. It is self-signed and needs
   only ReadUserData and WriteUserData, which a self-signed install may use.
3. Open RetroClock from the menu.

Updating from 0.2.1 to 0.2.5 keeps your alarms and settings: install 0.2.6 over it.

Version 0.2.1 has new app IDs (0xE7A3D50C, helper 0xE7A3D50D), because the earlier ones were
already used by another app. The phone treats it as a new app, so it can't read the settings
of 0.2.0 or older. When updating from those:

1. Open the old RetroClock and switch all its alarms off, so nothing is left in the phone's
   alarm service.
2. Remove the old RetroClock (Settings > Application manager).
3. Install 0.2.6 and set your alarms again.

## How alarms ring

Each alarm is saved in the phone's alarm service in RetroClock's own category, set so that the
phone shows nothing for it. When it is due, the alarm service wakes RetroClock, which rings it
with your sound and volume. A small helper program (`retroclockalarm.exe`, installed with the
app) opens RetroClock if it is closed.

A running timer has an entry a little before it ends, which opens RetroClock in the background,
so the timer rings on the second and RetroClock comes to the front.

When an alarm or timer rings, RetroClock first comes to the front and takes the keylock off,
then starts the sound. If the phone holds the sound back or stops it, RetroClock tries again a
moment later, a song falls back to the Chime, and after two tries a plain beep plays as well
until the sound comes, so an alarm is never silent while the phone can make a sound.

The six built-in sounds are installed as small WAV files in the app's private folder, so they
start at once; if one is missing, the app makes it in code.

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

## Credit

If you build on this, a link back to this repository is appreciated.

## License

MIT, see [LICENSE](LICENSE).
