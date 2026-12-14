# Building RetroClock

Needs the same setup as RetroTube and RetroGallery: the S60 3rd Edition FP2 (3.2) SDK with GCCE,
mifconv, Python 2.7 and ensymble, with this repo next to `symbian-sdk` and `retrosend/tools`.
Paths can be overridden with SDK, TOOLS, PY and ENS in the environment.

1. Run the PC tests of the portable core (any Linux or WSL box with g++):

       sh native-app/tests/run.sh

   It should end with `ALL PASS`.

2. Build and pack:

       sh native-app/build.sh

   This copies the sources to `build/fp2`, runs `bldmake bldfiles` and `abld build -k gcce urel`
   (holding `/tmp/symbian-build.lock`), makes the icon with mifconv and packs
   `dist/RetroClock-<version>.sis`, self-signed with a key made once in `cert/`.

3. If the build fails, the first errors are printed and the full log is `build/fp2/build.log`.

The app UID is 0xE7A3D5E1. The version is `RC_VERSION` in `symbian/app.hrh`.
Capabilities: ReadUserData and WriteUserData only (the phone's alarm service needs them; both
are allowed for a self-signed install).

## Not yet built

This first version was written and its core tested on a PC without the SDK; the Symbian code
was only checked against stand-in headers. Things the first real build may trip on:

- `KASCliCategoryClock` (the "clock alarm" category, used so alarms ring with the phone's own
  alarm screen) is in `asshddefs.h` on later SDKs. If the 3.2 SDK lacks it, define it in
  `clockmodel.cpp` as `const TUid KASCliCategoryClock = { 0x101F793A };`.
- `alarmclient.lib` / `alarmshared.lib` and `hwrmvibraclient.lib` names, as in the SDK's `epoc32/release/armv5/lib`.

## Install

Copy the .sis to the phone (`E:\Install\`), open it in the file manager and install to the
memory card. The app shows as RetroClock in the menu. Its log is `E:\retroclock_log.txt` and its
settings are in `C:\private\E7A3D5E1\clock.txt`.
