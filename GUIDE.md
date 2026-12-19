# Glove Compartment guide

[Back to the README](README.md)

## Requirements and tested setups

- GTA VI Xbox 1.0.2.1 (build `1794606036`).
- ViceHook, installed and working. This download doesn't include ViceHook or a runner.

**Keyboard works on every runner that loads ViceHook. On Vodka, the controller works too when the log line below says so.** The row reads the controller through Vodka's own input code, which changes between Vodka releases. Since 1.2.2 the mod finds that code by its shape when your Vodka build isn't one it already knows, so a Vodka update no longer has to break it. To check, open `mods\ViceHook.log` after loading a save:

- `Gloves: GameInput ready` or `Gloves: GameInput ready (reader found by scan)`: your controller works with the row.
- `Gloves: GameInput unavailable; keyboard navigation available`: use the keyboard for the row.

When Too Much Baggage is also installed, the two mods share one input hook, and the line may say `Stash Bag:` instead.

| Runner | ViceHook | Keyboard | Controller | Status | Last checked |
|---|---|---|---|---|---|
| Vodka 18 Dec 2026 update (`6B234131`) | 0.14.2 | ✅ | ✅ | ✅ Tested by author | 2026-12-18 |
| Vodka, earlier builds ² | 0.13.0, 0.14.0, 0.14.2 | ✅ | ✅ | ✅ Tested by author with 1.2.1 | 2026-12-18 |
| Vodka, other builds (including RDNA builds) | 0.3.2 or newer | should work | should work | ⚪ Untested. Send logs if the `GameInput` line says unavailable | – |
| Vodka 0.8.1 (runtime PE timestamp `6B261629`) | 0.19.0 | See test notes | See test notes | Author tested this mod individually | 2026-12-19 |
| CNF Larp Community v1.4-rc.2 (`d659cb9a8f76`) through Americas Launcher ⁴ | 0.19.0 | See test notes | See test notes | Author tested this mod individually | 2026-12-19 |
| VIctory and other larp builds | 0.3.2 or newer | should work | Depends on the runner and ViceHook | Untested with 1.2.4 | – |

The 19 December live passes used ViceHook 0.19.0 (release `5a42e27`) and earlier test binaries. The final headgear fix passed offline checks and is awaiting an in-game retest.

⁴ Controller support needs LARP to read the pad through SDL; the log then shows `LARP SDL pad filter ready` instead of `GameInput ready`. Tested with a DualSense after copying the runner's `bin\sdl\SDL3.dll` to `bin\SDL3.dll`; `play.log` then reports SDL3 input. Without that the runner reads the controller directly and the menu may still jump. This copy turns off DualSense adaptive triggers and light bar effects.

² Builds listed in the mod: PE timestamp `6B1B6AAC`, `6B1D04ED` or `6B1DABC2`. Only `6B1DABC2` was tested, with 1.2.1. The log line above is the easy way to check any build.

## Install

Copy `Gloves.asi` and the `GlovesUI` folder into the `mods` folder next to `ViceHook.dll`, then restart the game. To update, replace both and keep `Gloves.ini`.

## How to use it

At a wardrobe, open Accessories. Highlight Watches and press Down until Gloves is highlighted. Stash Bags comes first when Too Much Baggage is installed.

| In the wardrobe | Keyboard | Xbox controller | PlayStation controller |
|---|---|---|---|
| Move to the row | Arrow keys | D-pad ³ | D-pad ³ |
| Open the row, then save | Enter | A ³ | Cross ³ |
| Preview the next or previous pair | Left / Right arrows | D-pad Left / Right ³ | D-pad Left / Right ³ |
| Jump between styles | Up / Down arrows | D-pad Up / Down ³ | D-pad Up / Down ³ |
| Cancel | Esc or Backspace | B ³ | Circle ³ |

³ Only when the log shows `GameInput ready` (see above). Otherwise use the keyboard.

**Default** keeps the outfit's own gloves. **No gloves** takes them off. There are 237 pairs across Jason and Lucia, in ten styles. Pairs the game hasn't loaded are fetched when you stop on them, usually in under a second. A pair that can't be put on shows a short message, and your saved choice is kept.

## Known issues

| Symptom | What to do |
|---|---|
| A controller can't reach the row | Check the `GameInput` line in `ViceHook.log`. If it says unavailable, use the keyboard and post the log in #feedback |
| Windows Defender quarantines `ViceHook.dll` (`Trojan:Script/Wacatac.B!ml`) and nothing loads | Seen with ViceHook 0.14.2 on 18 Dec 2026. The flagged file is ViceHook, not this mod, and `!ml` means a machine-learning guess, which hook loaders often trigger. Get ViceHook again from its official release before you decide whether to restore it |
| Keyboard skips a row or a style | Use Glove Compartment 1.2.2 with Too Much Baggage 1.9.4. Older pairs move twice per key press |
| Fit looks off with long sleeves | Fit with long sleeves can vary |
| A different choice appears after changing clothes | Choices are keyed to recognised clothing, so changing clothes can select a different saved choice |

Images and requested clothing files stay loaded until the game exits. English only.

## Compatibility with other mods

- **Too Much Baggage 1.8 or newer:** works together. Keyboard navigation needs 1.9.3 or newer, and controller navigation on the 18 Dec Vodka update needs 1.9.4. Both rows share one input hook and one outfit key. The key ignores gloves, so changing gloves doesn't change the bag an outfit remembers.
- **Brian's Boatworks & Marina, Home Sweet Home:** author-tested alongside.
- **Wardrobe Studio, Homestead, ExtendedShops:** not tested. Another mod that changes the wardrobe menu may conflict.

## Saves and uninstalling

- `Gloves.ini` is created beside the plugin when you save. `[Gloves]` holds the choice per character and outfit. `[Stock]` holds each outfit's own gloves, so Default survives a restart. `[Restore]` is a crash guard: if the game stops twice in a row while putting on one pair, that pair is skipped for a session. Saved choices are never deleted.
- Game saves aren't modified.
- To uninstall, close the game and remove `Gloves.asi` and `GlovesUI`. Delete `Gloves.ini` too if you want to remove your choices.

## Getting help

See [Report a problem](README.md#report-a-problem) for community links and what to include in a bug report.

## Credits

ViceHook, MinHook and Kerosene. Their license texts are included. See [LICENSE](LICENSE).

## Building from source

Run `.\Build.ps1 -Tools .\tools` in PowerShell with these paths under `tools`:

- `zig-0.17.1/zig-x86_64-windows-0.17.1/zig.exe`
- `ViceHook-0.3.2/SDK` with `inc` and `lib`
- `minhook-v1.3.3` with `include` and `src`

The plugin and generated UI folder appear under `build`.
