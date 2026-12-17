# Build ZPEFM 1.2.2

Use a Linux x86-64 build host with Bash, Bubblewrap, GCC, GNU binutils, Python 3.11+ and the x86-64 MinGW-w64 cross tools including windres. The reference build uses GCC 16.2.0, binutils 2.47 and MinGW-w64 14.0.0.

1. Clone this repository or extract the source archive into a clean directory. Keep the included source tree and assets together.
2. Place the [ViceHook 0.11.0](https://github.com/0x000NULL/vicehook/releases/tag/v0.11.0) SDK in `SDK/`, with `SDK/inc/main.h` and `SDK/lib/ViceHook.lib`. Alternatively set `VICEHOOK_SDK` to its absolute path. The build checks five SHA-256 digests before compiling.
3. Set `MINGW_ROOT` to the cross-toolchain prefix if it differs from `/usr`. Its `bin` directory must contain the prefixed GCC, G++ and windres executables.
4. Run `bash build.sh` from the source directory. The isolated build runs the native physics, input, game-loop and wheel tests. Build artifacts stay under `build/`.

Only `build/ZPEFM.asi` goes in the player's mods folder. Run `sha256sum -c build/inputs.sha256` from the source directory to check the build inputs and ASI together. The test host `installed.exe` and the separate `fixture.test` are developer tools. The fixture enables test spawns and diagnostics. Production excludes them. Do not distribute either with the player ZIP.

The plugin embeds four original 48 kHz mono PCM WAVs. The charge cue includes the rising tone and the short full-power chime. To regenerate the sounds, run `python3 tools/render_sounds.py` before compiling. To regenerate the cover, run `rsvg-convert cover.svg -o cover.png` with Liberation Sans and Liberation Mono installed.
