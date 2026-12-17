![ZPEFM — Zero Point Energy Field Manipulator](cover.png)

# ZPEFM · Gravity Gun

**Version 1.1.0 · Offline single-player · Keyboard and mouse**

Catch a moving car, turn around and send it back down the street. Pull a loose prop into the air, carry it as you walk, then drop it gently or launch it. The player reaches, holds and pushes with one hand.

[**Download ZPEFM 1.1.0 for play**](https://github.com/NickStemerdink/ZPEFM/releases/download/v1.1.0/ZPEFM-1.1.0.zip) · [Release notes and checksums](https://github.com/NickStemerdink/ZPEFM/releases/tag/v1.1.0) · [Build from source](BUILD.md)

## Before you install

- Use the Xbox Series **1.0.2.1** game build. The plugin checks build ID `1794606036` and waits for story mode support.
- The reference setup uses **Vodka 0.7.7** and [**ViceHook 0.11.0**](https://github.com/0x000NULL/vicehook/releases/tag/v0.11.0) on Linux with Proton. Other hosts and native Windows remain unverified.
- **Back up your active save data.** Play on a separate copy if possible. ZPEFM uses Brass Knuckles and grants them if missing. The game can save that inventory change. This plugin does not isolate your saves.
- Extract `ZPEFM-1.1.0.zip` from the release. GitHub’s **Code → Download ZIP** contains the developer files. The game, compatibility layer and ViceHook are separate downloads.

## Install

1. Close the game. Open **Mods** in the Vodka launcher and choose **Open folder**.
2. Find the active `ViceHook.dll`. If you need it, extract only `bin/ViceHook.dll` from the official ViceHook 0.11.0 x64 release into the mods folder. Check the version before replacing a shared DLL.
3. Extract **ZPEFM.asi** from the player ZIP into that same folder. All three sounds are inside it. Keep just one copy. Move any older builds and renamed backups outside every active mods folder.
4. Return to the launcher. Enable **Native mods** and make sure both files are enabled. You can leave ViceMenu and VISE out.
5. Restart the game. Load an offline save, put away the phone and walk outside. Wait for the weapon to appear.

The files should be side by side, with no extra subfolder.

```text
mods/
  ViceHook.dll
  ZPEFM.asi
```

**Custom launchers** usually use the `mods` directory beside `vodka.exe`. If you set `LARP_MODS_DIR`, Vodka searches that extra directory first. Use the same directory as your active ViceHook and leave `LARP_NO_MODS` unset. A sandbox must make the chosen directory visible to Vodka.

## First throw

Hold **Tab** and move down and left to the **ZPEFM** brass knuckles. Release **Tab**. Aim at a loose object within 42 metres. The three-part sight turns cyan when it finds a target.

| Control | Action |
| --- | --- |
| Hold right mouse | Pull and carry. The sight turns amber. Keep moving and aiming. |
| Hold left while carrying | Release left to launch in the camera direction. Release right mouse before grabbing again. |
| Release right mouse first | Drop the target and cancel any charge. |
| Left mouse alone | Hold to charge, then release to push the target under the sight. |
| Tab, select the fist on the right | Return to ordinary interactions, including talking. |

Tap left for a short toss. Hold it for 1.6 seconds for maximum power. The requested speed rises from 3 to 150 m/s. The game controls collisions and final speed. Keep right held until you release left. Opening the wheel cancels the charge.

Picking someone up no longer forces a knockout. To set them down, aim low over clear ground and release right mouse. A hard throw triggers a brief knockout so the body can fly freely. Traffic, falls and impacts can still hurt or kill pedestrians.

Try loose props, vehicles, pedestrians or animals. Fixed scenery, attached items, vehicle occupants, mission entities and player characters are excluded. Opening the wheel, losing focus or entering a vehicle releases a held target. Large vehicles hover farther away. Aim slightly up for a longer throw.

## Troubleshooting

- **No label.** Select the brass knuckles anyway. The name is cosmetic. ZPEFM checks icon colours in the foreground game window only while the wheel is open. It stores no screenshots. We verified this wheel layout in version 1.0 at 1920 × 1080, 2560 × 1440 and 3840 × 2160. It targets 16:9 from 1080p through 4320p. A different HUD layout or colour profile can leave the original name visible. The game still selects the weapon by ID.
- **No sight.** Make sure you are on foot with the knuckles drawn. After a drop, death or arrest, release both mouse buttons, close the wheel and wait on foot for the knuckles to return. Check for other mods that replace the knuckles or capture the mouse.
- **Nothing loads.** Open the latest `ViceHook.log` beside the DLL. Look for `plugin ZPEFM.asi loaded`, then `ZPEFM | loaded 1.1.0` and `ZPEFM | selected`. An unsupported build disables the plugin. Error 127 can mean the installed loader lacks an imported function. Verify the ViceHook version and remove duplicates.
- **No sound.** Check the game audio device and look for `ZPEFM | sound unavailable`. No WAV files need to be installed.

## Update or remove

Close the game. Replace `ZPEFM.asi` to update, or remove it to uninstall. Keep any shared `ViceHook.dll` in place. Return to your backup if you want the original inventory. Removing the plugin does not roll back saves.

Independent community mod. See [credits and third-party notices](CREDITS.md).
