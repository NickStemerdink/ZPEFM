# Build ZPEFM 2.0.0

The source archive builds one plugin for the gravity gun, Pulse and MAD, plus an optional scene depth renderer. The build needs no game files, player data or network access.

## Requirements

Use x86-64 Linux with Bash, GNU coreutils, Bubblewrap, native G++ and an x86-64 MinGW-w64 toolchain with G++, windres and the Direct3D 12 headers and import libraries. The reference cross build uses GCC 16.2.0, binutils 2.47 and MinGW-w64 14.0.0. Other toolchain versions may produce different hashes.

1. Extract the source archive into a clean directory. Keep the included directory layout.
2. Place the [ViceHook 0.15.0 SDK](https://github.com/0x000NULL/vicehook/releases/tag/v0.15.0) in `SDK/`, with `SDK/inc/main.h` and `SDK/lib/ViceHook.lib`. Alternatively, set `VICEHOOK_SDK` to the absolute path of the SDK directory. The script checks the hashes of four headers and the import library.
3. Set `MINGW_ROOT` if the cross toolchain lives outside `/usr`. Its `bin/` directory should contain `x86_64-w64-mingw32-g++` and `x86_64-w64-mingw32-windres`.
4. Run these commands from the source directory.

```sh
bash build.sh
sha256sum -c build/inputs.sha256
```

The build runs the native physics, targeting, weapon wheel and combined tool simulations inside Bubblewrap. It prints SHA-256 hashes for the two outputs. The local manifest checks for changes to the inputs and outputs after compilation. To compare with the release, check the hashes against the entries in the player ZIP's `SHA256SUMS.txt`.

## Player files

- `build/ZPEFM.asi` goes beside `ViceHook.dll`. Remove any old `MAD.asi` before starting the game.
- `build/amd_fidelityfx_loader_dx12.dll` is the optional renderer adapter. Keep it separate from the original AMD libraries. Follow the [setup instructions](README.md) for the required paths.

## Additional tests and assets

The build compiles three Windows test programs without running them. Keep these out of the game and player package.

- For the loader check, place `installed.exe`, `ZPEFM.asi` and a verified ViceHook 0.15.0 `ViceHook.dll` in an otherwise empty directory in an isolated Wine environment. Run `installed.exe --combined` there to check plugin loading, version information and all 12 embedded sounds.
- `gpu.exe` and `gpu-packed.exe` exercise the Direct3D 12 renderer with standard and packed color buffers.

The source includes all 12 mono 48 kHz WAV files. To regenerate them, run `python3 tools/render_sounds.py` and `python3 mad/tools/render_sounds.py` with Python 3.11 or later before building.
