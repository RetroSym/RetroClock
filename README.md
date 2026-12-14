# RetroClock

A clock app for the Nokia 808 PureView (Symbian Belle), in the style of a modern phone clock:
alarms, world clock, timers, stopwatch and bedtime, on a dark theme with smooth
(anti-aliased) shapes and its own stroked digits.

- Alarms are handed to the phone's own alarm service, so they ring with the app closed,
  with the phone's alarm screen, tone and snooze.
- Timers ring in the app (chime and vibration), with a backup alarm in the phone's alarm
  service in case the app is closed.
- The world clock has its own table of 246 cities with 2026 daylight-saving rules.

`native-app/` holds the code: `core/` is portable C++ with PC tests (`tests/run.sh`),
`symbian/` is the S60 3.2 UI. See `native-app/BUILD.md` and `native-app/TEST.md`.
