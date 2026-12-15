#!/bin/sh
# Packs build/fp2/out/* into dist/RetroClock-<version>.sis, self-signed (cert/ is made once, git-ignored).
# On the phone: install to E: (installers live in E:\Install\, old ones in E:\Install\old\).
# Platform dependency: S60 3rd Edition (0x101F7961), as every app of this repo set.
set -e
cd "$(dirname "$0")"
NOKIA=$(cd ../.. && pwd)
TOOLS=${TOOLS:-$NOKIA/retrosend/tools}
PY=${PY:-$TOOLS/mamba/py27/bin/python2}
ENS=${ENS:-$TOOLS/ensymble/src/ensymble.py}
VERSION=${1:-$(sed -n 's/^#define RC_VERSION "\([0-9.]*\)".*/\1/p' symbian/app.hrh)}
O=build/fp2/out
mkdir -p cert
if [ ! -f cert/key.pem ]; then
  openssl req -x509 -newkey rsa:1024 -sha1 -nodes -not_before 20080101000000Z -not_after 20371231000000Z \
    -subj "/CN=RetroClock/O=RetroClock" -keyout cert/key.pem -out cert/cert.pem 2>/dev/null
  openssl rsa -in cert/key.pem -traditional -out cert/key.pem 2>/dev/null
fi
S=build/sis
rm -rf "$S" && mkdir -p "$S/sys/bin" "$S/resource/apps" "$S/private/10003a3f/import/apps" "$S/private/e7a3d50c/sounds"
cp "$O/retroclock.exe" "$O/retroclockalarm.exe" "$S/sys/bin/"
cp "$O/retroclock.rsc" "$O/retroclock_aif.mif" "$S/resource/apps/"
cp "$O/retroclock_reg.rsc" "$S/private/10003a3f/import/apps/"
# RetroClock's own alarm sounds, ready to play (made by tests/test_sounds.cpp:
# cd tests && SOUNDS_OUT=../data/sounds sh run.sh)
cp data/sounds/*.wav "$S/private/e7a3d50c/sounds/"
mkdir -p dist
"$PY" "$ENS" simplesis --uid=0xE7A3D50C --version="$VERSION" --caption="RetroClock" --vendor="RetroClock" \
  --cert=cert/cert.pem --privkey=cert/key.pem "$S" "dist/RetroClock-$VERSION.sis" </dev/null >build/simplesis.log 2>&1 \
  || { cat build/simplesis.log; exit 1; }
echo "dist/RetroClock-$VERSION.sis: $(wc -c <"dist/RetroClock-$VERSION.sis") bytes"
