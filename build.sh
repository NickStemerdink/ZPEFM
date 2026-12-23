#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
umask 077
mkdir -p build

sdk=$(realpath -e -- "${VICEHOOK_SDK:-$PWD/SDK}")
mingw=$(realpath -e -- "${MINGW_ROOT:-/usr}")
(cd "$sdk" && sha256sum --quiet -c -) <<'SUMS'
ae515789245218824629bfe327bcbfa0deabb9817032fdce4fbe35ca77a08b10  inc/main.h
431a5ca7898dca8ecf1f62fec8958b78eb2e9825e93a648e83f7ad59682ba127  inc/nativecaller.h
7cb57b583bf8d7346476a1cd98f61e49595a4bf7eda73603591cfb7223a8ef43  inc/natives.h
4844da41634fcd145481ebfe0f2f6f897fc079dc40ba60f018e6619685cf01cb  inc/types.h
9c307b15c07a189f2a4978f94ccfd083940a173f8d56cd3fdf0aaa7014022224  lib/ViceHook.lib
SUMS

inputs=$(sha256sum build.sh src/*.cpp src/*.hpp src/*.h src/*.rc assets/*.wav \
    tests/*.cpp tests/*.inc tests/stub/*.h tools/render_sounds.py \
    mad/src/* mad/tests/simulation.cpp mad/tests/*.inc mad/assets/*.wav mad/tools/render_sounds.py \
    renderer/*.cpp renderer/*.hpp renderer/*.hlsl renderer/tests/gpu.cpp)

lib64=usr/lib
if [[ -e /usr/lib64/ld-linux-x86-64.so.2 ]]; then
    lib64=usr/lib64
fi
sandbox=(bwrap --unshare-all --new-session --die-with-parent --clearenv
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib --symlink "$lib64" /lib64
    --dev /dev --proc /proc --tmpfs /tmp --ro-bind "$mingw" /mingw --ro-bind "$sdk" /sdk
    --bind "$PWD/build" /out --setenv PATH /mingw/bin:/usr/bin --setenv SOURCE_DATE_EPOCH 0 --chdir /out)

"${sandbox[@]}" --ro-bind "$PWD/src" /src --ro-bind "$PWD/tests" /tests --ro-bind "$PWD/assets" /assets \
    --ro-bind "$PWD/mad/src" /mad/src --ro-bind "$PWD/mad/assets" /mad/assets \
    --ro-bind "$PWD/mad/tests" /mad/tests /usr/bin/bash -euc '
    flags=(-std=c++17 -O2 -Wall -Wextra -Werror)
    combined=(-DZPEFM_COMBINED -I/mad/src)
    g++ "${flags[@]}" -I/src -isystem /sdk/inc /tests/physics.cpp -o physics-test
    ./physics-test
    g++ "${flags[@]}" -I/tests/stub -I/src -isystem /sdk/inc /tests/simulation.cpp -o simulation-test
    ./simulation-test
    g++ "${flags[@]}" -I/src /tests/wheel.cpp -o wheel-test
    ./wheel-test
    g++ "${flags[@]}" -I/tests/stub -I/src "${combined[@]}" -isystem /sdk/inc \
        /mad/tests/simulation.cpp -o combined-test
    ./combined-test
    x86_64-w64-mingw32-g++ "${flags[@]}" -static -s -Wl,--no-insert-timestamp \
        /tests/installed.cpp -lversion -o installed.exe
    x86_64-w64-mingw32-windres -I/src -I/assets "${combined[@]}" -I/mad/assets -O coff /src/plugin.rc sounds.o
    x86_64-w64-mingw32-g++ "${flags[@]}" -static -shared -Wl,--no-insert-timestamp -s \
        -I/src "${combined[@]}" -isystem /sdk/inc /src/plugin.cpp /mad/src/mad.cpp \
        sounds.o /sdk/lib/ViceHook.lib -lwinmm -lgdi32 -o ZPEFM.asi
    sha256sum ZPEFM.asi > ZPEFM.sha256
'

"${sandbox[@]}" --ro-bind "$PWD/renderer" /src --ro-bind "$PWD/src" /shared \
    --ro-bind "$PWD/mad/src" /mad /usr/bin/bash -euc '
    flags=(-std=c++17 -O2 -Wall -Wextra -Werror -I/out -I/src -I/shared -I/mad -isystem /sdk/inc -static -s -Wl,--no-insert-timestamp)
    libs=(-ld3d12 -ldxguid -ld3dcompiler_47)
    {
        echo "static const char shaderSource[]=R\"HLSL("
        cat /src/tube.hlsl
        echo ")HLSL\";"
    } > shader.inc
    x86_64-w64-mingw32-g++ "${flags[@]}" -c /src/renderer.cpp -o renderer.o
    x86_64-w64-mingw32-g++ "${flags[@]}" /src/tests/gpu.cpp renderer.o "${libs[@]}" -o gpu.exe
    x86_64-w64-mingw32-g++ "${flags[@]}" -DPACKED_TEST /src/tests/gpu.cpp renderer.o "${libs[@]}" -o gpu-packed.exe
    x86_64-w64-mingw32-g++ "${flags[@]}" -shared /src/adapter.cpp renderer.o "${libs[@]}" -o amd_fidelityfx_loader_dx12.dll
    sha256sum amd_fidelityfx_loader_dx12.dll > renderer.sha256
'

printf '%s\n' "$inputs" | sha256sum --quiet --check -
{
    printf '%s\n' "$inputs"
    sha256sum build/ZPEFM.asi build/amd_fidelityfx_loader_dx12.dll
} > build/inputs.sha256
sha256sum build/ZPEFM.asi build/amd_fidelityfx_loader_dx12.dll
