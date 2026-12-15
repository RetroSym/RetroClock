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

The app UID is 0xE7A3D50C and the alarm helper's (`retroclockalarm.exe`) is 0xE7A3D50D,
registered in the owner's UID list. Versions up to 0.2.0 used 0xE7A3D5E1 and 0xE7A3D5E2,
which clashed with another app, so 0.2.1 is a new app to the phone.
The version is `RC_VERSION` in `symbian/app.hrh`.
Capabilities: ReadUserData and WriteUserData for the app, ReadUserData for the helper (the
phone's alarm service needs them; both are allowed for a self-signed install).

The six built-in alarm sounds ship as WAV files in `data/sounds/` and are installed to the
app's private folder (`private\E7A3D50C\sounds\`). They are made by `tests/test_sounds.cpp`;
after changing `core/sounds.cpp`, write them again with
`cd native-app/tests && SOUNDS_OUT=../data/sounds sh run.sh sounds`.
The volume keys use RemCon (`remconcoreapi.lib`, `remconinterfacebase.lib`), as RetroYTM does
(`symbian/volkeys.*` is copied from it).

Notes from the real builds: `EPOCPROCESSPRIORITY` is not supported by this SDK's bldmake, so
the helper's .mmp leaves it out.

## Install

Copy the .sis to the phone (`E:\Install\`), open it in the file manager and install to the
memory card. The app shows as RetroClock in the menu. Its log is `E:\retroclock_log.txt` and its
settings are in `C:\private\E7A3D50C\clock.txt`.
