# Credits and dependencies

ZPEFM includes the gravity gun, Pulse, the Molecular Attachment Device (MAD), the optional scene depth renderer and 12 synthesized sound effects. The name is a nod to the gravity gun in Half-Life 2. This independent project has no affiliation with Valve, Rockstar Games or Take-Two.

- [ViceHook 0.15.0](https://github.com/0x000NULL/vicehook/releases/tag/v0.15.0) by Ethan Aldrich supplies the SDK at commit `b1ac3a08b071a6f25ce2f0845652244e07f32f73`. See its [MIT license](licenses/vicehook/LICENSE) and [third-party notices](licenses/vicehook/NOTICE.md).
- ViceHook generates C++ wrappers from the GTA VI NativeDB in ScriptHook VI, commit `505c54a`, under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The plugin uses the SDK headers unchanged and reads model keys at full 64-bit width.
- The [Cfx.re joint reference](https://github.com/citizenfx/natives/blob/master/PED/SetIkTarget.md) helped identify arm indices. The ViceHook weapon list and [Kerosene catalog](https://github.com/ACDevkit/Kerosene/blob/0d799f49cad295bd611cc6bdcd93ab3e604b825d/src/weapons_catalog.inc) supplied melee identifiers. ViceHook's `menu/spawnlist.h` provided vehicle, officer and street fixture identifiers.
- MAD uses gesture names and the animation settings layout from ViceHook's `menu/cliplist.h` and `menu/pages/animations.cpp`. It references animations already in the game.
- The optional renderer follows [Vodka's FidelityFX interface](https://github.com/skuza-oss/vodka/blob/6a4f304a73eb96a7ba3504a956ec93f4d6527614/crates/larp-gpu/src/ffx.rs). The adapter and shader in `renderer/` require the original AMD provider for rendering.
- The binaries use MinGW-w64. See the [runtime notices](licenses/COPYING.MinGW-w64-runtime.txt) and [additional notices](licenses/COPYING.MinGW-w64.txt).

The release archives exclude game files, saves, [Vodka](https://github.com/skuza-oss/vodka/releases/tag/v0.9.0), ViceHook binaries and AMD libraries. The included third-party licenses apply to their respective components. No separate open-source license is granted for the original ZPEFM or MAD code, sounds or artwork.
