# Checks on the phone (Nokia 808, Belle)

Look and feel
- Every screen: no jagged edges on round cards, toggles, the + button, rings and the big digits.
- Tab bar: five tabs, the chosen one has a pill; switching is instant.
- Scrolling long lists (alarms, cities, city search, laps) is smooth.

Update to 0.2.6 (sounds no longer hang: while a sound opens the screen draws slowly and the song search waits, so the phone's sound system gets the CPU)
- Alarm a minute ahead, keylock on, screen off, RetroClock open and closed: it rings out loud
  at once, without touching the lock switch. In E:\retroclock_log.txt: "ringer: opened 0 ...
  in N ms, M frames" with N well under a second; no "open gave up" lines.
- Sound page: tap a sound, then another about a second later, many times in a row (built-in
  sounds and songs): each plays (a short pause of up to half a second before the next one).
- First sound tapped right after the app opens (songs still being looked for) plays.
- If a sound still hangs: the "ringer: open gave up after N ms, M frames" line shows how much
  the screen drew meanwhile (M should be small, about 6 a second).

Update to 0.2.5 (sounds play again: the screen no longer starves the audio, default sounds, volume keys, locked alarms)
- Installs over 0.2.2 and keeps its alarms and settings.
- Top bar: the time shows small at the top right of every tab and page and turns over each
  minute; it follows Settings > 24-hour time.
- Sound page: a built-in sound starts at once when tapped (no wait).
- Volume keys on the sound page: the slider moves and the sound playing gets louder or quieter
  at once; nothing playing: the chosen sound plays at the new volume. In the alarm editor: a
  toast "Alarm volume N" and the Sound row shows it; Save keeps it.
- While an alarm or timer rings: the volume keys change it ("Volume N"), this ring only.
- Volume keys while RetroClock is in the background: the phone's own volume works as before.
- "Songs on this phone": the chosen song (if any) with a tick, then All songs, Artists, Albums
  and Folders with counts. Artists shows each artist with its number of songs (Unknown artist
  last); an artist shows its songs with the album under each; a tap plays, a second tap stops,
  the tick moves to it, and back to the sound page shows it chosen. Albums and Folders the same.
  "Reading artists and albums..." shows for a moment the first time.
- Alarm a minute ahead with the keylock on and the screen off, RetroClock in the background
  and closed: it rings out loud straight away, without touching the lock switch. Same for a
  timer. If it rings silently, E:\retroclock_log.txt has the "ringer:" lines.

Update to 0.2.2 (sounds and closed timers)
- Installs over 0.2.1 and keeps its alarms and settings.
- Alarm sound page: "RetroClock sounds" lists Chime, Bell, Digital, Beacon, Marimba and Birds,
  then Silent; each plays when tapped. "Songs" shows "Looking for songs on the phone..." for a
  moment, then the songs from E:, F: and C:\Data with their folder under each name; a song
  plays when tapped and can be saved as the alarm's sound.
- An alarm a minute ahead rings out loud with a built-in sound and with a song, app open and
  closed. If not, E:\retroclock_log.txt has "ringer: playing, volume X of Y" or the error.
- Timer of 1 min 30 s, then Exit RetroClock: it opens by itself shortly before the end and
  rings on the second, not up to a minute late.

Update to 0.2.1 (new app IDs)
- With the old RetroClock's alarms switched off and the app removed, 0.2.1 installs and opens
  with no alarms; the phone's own Clock app shows no RetroClock entries.

Alarms (since 0.2.0: RetroClock rings them itself)
- New alarm with + and the dial: a toast says how long until it rings. It does NOT show in the
  phone's own Clock app, and the phone's Clock alarms made by 0.1.x are gone after RetroClock
  is opened once.
- Alarm a minute ahead, RetroClock open: at the minute the full-screen ring page shows the time,
  the alarm's name, Snooze N min and Stop, with the alarm's sound at its volume.
- Same, with RetroClock closed (Exit from the menu): RetroClock opens by itself within a few
  seconds of the minute and rings.
- Same, with the keylock on and the screen off: the screen lights, the keylock comes off while
  it rings and goes back on after Stop or Snooze.
- Snooze: the toast says until when; the card says "Snoozed until ... Dismiss"; it rings again
  then. Tapping that line ends the snooze.
- Nothing pressed: it stops by itself after Settings > Silence after, with a toast.
- Silent profile: does the alarm still play its sound? (the phone may mute it; vibration stays)
- Per alarm: Sound row opens the sound page. Volume slider plays the chosen sound at the new
  volume on release; Gradually increase volume starts quiet. Tapping a sound plays it (pause icon
  while it plays), a second tap stops it; the check moves to it. Chime and Silent (vibrate only)
  are at the top. Save keeps the sound, back arrow doesn't.
- Vibrate row in the editor; a silent alarm keeps vibration on.
- Restart the phone, do not open RetroClock: at the alarm the phone shows its own note
  "<name> (open RetroClock)" a minute later (Settings > Backup reminder on). Open RetroClock once
  and alarms ring by themselves again.
- Settings: Snooze length and Silence after menus; Backup reminder switch.
- Repeating days (open a card, tap the day circles, Save): rings on those days only.
- Time picker: the keyboard icon switches to typed Hour and Minute with a keypad;
  the clock icon switches back; AM/PM and OK work in both.
- Change the phone's time zone or clock: alarms still ring at the same wall-clock time.
- E:\retroclock_log.txt shows "alarm add", "helper start", "alarm N rings" and the player's
  steps ("ringer: ...") if something doesn't ring.

World clock
- Add Kolkata, London, New York, Sydney: names, "ahead/behind" texts and times match the phone.

Timers
- Keypad: type 1 3 0 → 1m 30s; the chips set 1, 5, 10, 15 minutes.
- Timer rings with a chime and vibration (Settings can turn vibration off), the app comes to the front.
- Start a 1 minute timer and close the app: RetroClock opens and rings within a minute after it ends.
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
