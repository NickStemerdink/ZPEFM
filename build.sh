#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
umask 077
mkdir -p build
# Bind the player binary to the exact sources included in its source archive.
inputs=$(sha256sum build.sh src/*.cpp src/*.hpp src/*.h src/*.rc tests/*.cpp \
    tests/*.inc tests/stub/*.h assets/*.wav tools/render_sounds.py)
sdk=$(realpath -e -- "${VICEHOOK_SDK:-$PWD/SDK}")
mingw=$(realpath -e -- "${MINGW_ROOT:-/usr}")
(cd "$sdk" && sha256sum --quiet -c -) <<'SUMS'
37e3e79023e7a2fa4b3d8737bd6010c267e11e3cff7e5a9e0777bca19b47f61d  inc/main.h
431a5ca7898dca8ecf1f62fec8958b78eb2e9825e93a648e83f7ad59682ba127  inc/nativecaller.h
7cb57b583bf8d7346476a1cd98f61e49595a4bf7eda73603591cfb7223a8ef43  inc/natives.h
db03d60ec3b8c81b605d6e690771cf3894438f2f697d94c0d20b7cc57264bb3e  inc/types.h
57dcce9465df0ad84c8c4fe08676fc983fbe4dc7e556db001286906988441351  lib/ViceHook.lib
SUMS
bwrap --unshare-all --new-session --die-with-parent --clearenv \
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib --symlink usr/lib /lib64 \
    --dev /dev --proc /proc --tmpfs /tmp --ro-bind "$mingw" /mingw \
    --ro-bind "$sdk" /sdk --ro-bind "$PWD/src" /src --ro-bind "$PWD/tests" /tests \
    --ro-bind "$PWD/assets" /assets --bind "$PWD/build" /out --setenv PATH /mingw/bin:/usr/bin \
    --setenv SOURCE_DATE_EPOCH 0 --chdir /out /usr/bin/bash -ec '
    flags=(-std=c++17 -O2 -Wall -Wextra -Werror)
    g++ "${flags[@]}" -I/src -isystem /sdk/inc /tests/physics.cpp -o physics-test
    ./physics-test
    g++ "${flags[@]}" -I/tests/stub -I/src -isystem /sdk/inc /tests/simulation.cpp -o simulation-test
    ./simulation-test
    g++ "${flags[@]}" -I/src /tests/wheel.cpp -o wheel-test
    ./wheel-test
    x86_64-w64-mingw32-g++ "${flags[@]}" -static -s -Wl,--no-insert-timestamp \
        /tests/installed.cpp -lversion -o installed.exe
    x86_64-w64-mingw32-windres -I/src -I/assets -O coff /src/plugin.rc sounds.o
    compile_plugin() {
        x86_64-w64-mingw32-g++ "${flags[@]}" -static -shared -Wl,--no-insert-timestamp -s \
            -isystem /sdk/inc /src/plugin.cpp sounds.o /sdk/lib/ViceHook.lib -lwinmm -lgdi32 -o "$@"
    }
    compile_plugin ZPEFM.asi
    compile_plugin fixture.test -DZPEFM_TEST
    objdump -p ZPEFM.asi | grep "DLL Name:"
    sha256sum ZPEFM.asi > ZPEFM.sha256
    sha256sum fixture.test > fixture.sha256
'
printf '%s\n' "$inputs" | sha256sum --quiet --check -
{
    printf '%s\n' "$inputs"
    sha256sum build/ZPEFM.asi
} > build/inputs.sha256
