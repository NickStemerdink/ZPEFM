# Credits and dependencies

ZPEFM includes an original gameplay script, hand controls, reticle, lettering, synthesized sound effects and cover. The release packages contain no game files, saves or third-party game artwork. The GIF in the GitHub README shows recorded gameplay. The name is a nod to the gravity gun in Half-Life 2. This is an independent project with no affiliation with Valve, Rockstar Games or Take-Two.

- [ViceHook 0.11.0](https://github.com/0x000NULL/vicehook/releases/tag/v0.11.0) by Ethan Aldrich supplies the plugin SDK. The build uses commit `5e6be3977720277ccb9506e4da48e22b7fb69ed0`. See the [MIT license](licenses/vicehook/LICENSE) and [upstream notices](licenses/vicehook/NOTICE.md). The runtime DLL and ViceMenu are separate.
- ViceHook's generated native wrappers derive from the GTA VI NativeDB in ScriptHook VI, commit `505c54a`, under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The SDK turned those entries into C++ wrappers. ZPEFM uses the SDK headers unchanged and reads a model key at full 64-bit width. See the upstream notices for source details.
- The [Cfx.re joint reference](https://github.com/citizenfx/natives/blob/master/PED/SetIkTarget.md) helped identify arm indices. The SDK's weapon and model lists informed the item and test selections.
- The binary uses MinGW-w64. See the [runtime notices](licenses/COPYING.MinGW-w64-runtime.txt) and [additional notices](licenses/COPYING.MinGW-w64.txt).
- The [Vodka 0.7.7](https://github.com/skuza-oss/vodka/releases/tag/v0.7.7) runtime is a separate dependency.

The included third-party licenses apply to their respective components. No separate open-source license is granted for the original ZPEFM code or artwork.
