![ZPEFM fan art in Vice City](https://raw.githubusercontent.com/NickStemerdink/ZPEFM/v1.2.2/docs/portwatch-vice-city.png)

# Zero Point Energy Field Manipulator

**ZPEFM 2.0.0 · Offline single-player · Keyboard and mouse**

Link two cars with the Molecular Attachment Device (MAD). Switch to the gravity gun, lift the first car and throw it. When the cable pulls tight, the second car follows. Switch to Pulse to send a pressure wave down the street.

[**Download the player ZIP**](https://github.com/NickStemerdink/ZPEFM/releases/download/v2.0.0/ZPEFM-2.0.0-mod.zip) · [Release notes and checksums](https://github.com/NickStemerdink/ZPEFM/releases/tag/v2.0.0) · [Build guide](https://github.com/NickStemerdink/ZPEFM/blob/v2.0.0/BUILD.md) · [Gravity gun demo from 1.2.2](https://raw.githubusercontent.com/NickStemerdink/ZPEFM/v1.2.2/docs/zpefm-overview.gif)

## Install or upgrade

**Back up your save first.** Both tools use the bottom-left **Melee** slot. They keep your knife or other recognized melee weapon. If the slot is empty, the plugin requests brass knuckles. The game can save that change.

The reference setup uses Xbox Series build **1.0.2.1** with [Vodka 0.9.0](https://github.com/skuza-oss/vodka/releases/tag/v0.9.0) and [ViceHook 0.15.0](https://github.com/0x000NULL/vicehook/releases/tag/v0.15.0) on Linux with Proton. Native Windows and other hosts remain unverified.

1. Close the game. Download `ZPEFM-2.0.0-mod.zip` and check its SHA-256 against `SHA256SUMS.txt` on the release page.
2. Open Vodka's active mods folder. Move any standalone **MAD.asi**, old **ZPEFM.asi** and renamed copies outside all active mods folders.
3. If you need ViceHook, copy `bin/ViceHook.dll` from its x64 release into that folder. Check the version before replacing a shared DLL.
4. Copy **`mods/ZPEFM.asi`** from the player ZIP directly beside `ViceHook.dll`. This single plugin includes all three modes and all 12 sounds. Leave the optional `renderer/` folder aside for now.
5. Enable native mods and both files in your launcher. Start the game, load an offline save and wait until you can walk around.

## Choose a tool

Release both mouse buttons before switching. Use **1** and **2** on the number row with the wheel closed.

| Key | Action |
| --- | --- |
| **1** | Draw the gravity gun. Tap again to switch between single shots and Pulse. |
| **2** | Draw MAD. Tap again to return to ordinary melee controls. |
| **C** | Look behind you while using a tool. |
| Scroll once | Return to ordinary melee controls. |

To use the wheel, hold **Tab** on the Weapons page and highlight **Melee** at the lower left. Press **1** or right-click for ZPEFM. Press **2** or left-click for MAD. Release **Tab**. **Wait for the weapon to come out and the tool sight to appear before clicking.**

If you see the original weapon label, use the number keys. The custom label and wheel clicks rely on recognizing the brass knuckles icon and selection border at 16:9, from 1080p to 4320p. A knife, a different layout or a color change can prevent recognition. The plugin samples the foreground game window and saves no screenshots.

For normal interactions, select fists or another weapon. Release both mouse buttons and wait for the tool sight to disappear.

## Gravity gun and Pulse

Aim at a loose prop, vehicle, pedestrian or animal. The sight turns cyan over a valid target within 180 m. Aim at a visible body panel for cars near walls. Only objects loaded by the game can respond.

- **Hold right mouse** to pull and carry. The sight turns amber. Release right first to drop.
- **Keep right held and release left** to throw. Release right before grabbing again.
- **Release left alone** to push one target. In Pulse mode this sends a wave through a 90° cone up to 90 m away. A rising pair of notes and double arcs confirm Pulse. Wait for the arcs to turn cyan before firing again. Holding right still grabs one target.

A quick click under 200 ms requests full power. For a gentle toss, release just after the rising tone starts. Power builds until the chime at 1.8 seconds. Opening the wheel, losing focus or entering a vehicle releases a held target. Hard throws can knock people out. Falls and impacts can cause injuries.

## MAD cables

Aim within 42 m. A coral dot marks a movable target. Blue marks a fixed point.

| Input | Action |
| --- | --- |
| Left-click two points | Link them. Each further click adds a cable from the last point. |
| Hold left as you connect | Reel in the new cable. Release to stop. Fixed spans cannot be reeled in. |
| Right-click empty sky | End the chain and keep the cables. |
| Right-click a highlighted cable | Cut the cable. Check which strand brightens at a junction. |
| **R** | Clear all cables and the current point. |

Switching tools keeps completed links and cancels an unfinished one. Each taut cable pulls along its length. Obstacles and fixed anchors can stop a chain. A cable between two posts can rebound a passing car.

## Optional depth renderer

The ASI works on its own. It draws projected cables and applies Pulse physics with the double-arc sight. The optional renderer adds the visible wave and lets solid scenery hide cables.

**Never overwrite the original AMD loader.** The adapter requires a custom Vodka and Proton setup with two separate read-only directories. Skip this step if your launcher cannot provide them.

- Make the ZIP's `renderer/` directory available as `Z:\probe` in Wine. It contains the adapter named `amd_fidelityfx_loader_dx12.dll`.
- Make the original AMD loader and upscaler available together as `Z:\fsr`. The adapter forwards calls to `Z:\fsr\amd_fidelityfx_loader_dx12.dll`.
- For this launch only, select FSR, set `LARP_FSR_PATH` to `Z:\probe` and leave frame generation off. Use a fixed resolution. Check the host log for `[DepthProbe] AMD provider ready=1`.

If the provider fails, restore your original FSR settings and remove the adapter mapping. Keep both original AMD files intact.

## Troubleshooting and removal

- **No sight.** Close the phone and wheel, release both mouse buttons and press **1** on foot. After a pause or vehicle exit, check the sight again before clicking.
- **Nothing loads.** In the active `ViceHook.log`, look for `plugin ZPEFM.asi loaded`, then `ZPEFM | loaded 2.0.0`, `ZPEFM pulse | ready` and `MAD | ready`. An unsupported build disables the plugin.
- **Remove the mod.** Close the game and remove `ZPEFM.asi`. Undo any renderer settings. Keep shared dependencies in place. Restore your backup if you want the previous inventory.

[Credits and dependencies](CREDITS.md)
