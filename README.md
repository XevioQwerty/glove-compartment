# Glove Compartment

*Mods that feel like they belong.*

Version 1.2 · [Changelog](CHANGELOG.md)

Expanded glove customization for GTA VI. Access hidden, story-exclusive and NPC glove styles directly through the wardrobe, with on-demand clothing streaming and outfit-specific persistence.

GTA VI Xbox build 1.0.2.1 (game build 1794606036), Vodka with ViceHook. Works alone or together with Too Much Baggage 1.8. Needs nothing else: no NMVI, no replaced archives.

## Install
Copy `Gloves.asi` and the `GlovesUI` folder into the `mods` folder next to `ViceHook.dll`. Remove them to uninstall. `Gloves.ini` is created beside the plugin when you save; keep it when updating.

## Use
At a wardrobe open Accessories. Highlight Watches, press Down until Gloves is highlighted (Stash Bags comes first when installed). Press Select to browse, Left/Right to preview, Up/Down to jump between styles, Select to save, Back to cancel. Default keeps the outfit's own gloves, No gloves takes them off.

237 pairs across Jason and Lucia in ten styles are offered. Pairs the game has not loaded are fetched when you stop on them, usually in under a second. A pair that cannot be put on shows a short message and your saved choice is kept.

## Together with Too Much Baggage
Install Too Much Baggage 1.8 or newer. Both rows share one input hook and one outfit key, which ignores gloves, so changing gloves does not change the bag an outfit remembers.

## Files
`Gloves.ini`: `[Gloves]` the choice per character and outfit, `[Stock]` each outfit's own gloves (so Default survives a restart), `[Restore]` a crash guard: if the game stops twice in a row while putting on one pair, that pair is skipped for a session. Saved choices are never deleted.

## Known limits

Images and requested clothing files remain loaded until the game exits. Fit with long sleeves can vary. Choices are keyed to recognized clothing, so changing clothes can select a different saved choice. English only.

## Credits

ViceHook, MinHook and Kerosene. Their license texts are included.

## Building from source

Run `.\Build.ps1 -Tools .\tools` in PowerShell with these paths under `tools`.

- `zig-0.17.1/zig-x86_64-windows-0.17.1/zig.exe`
- `ViceHook-0.3.2/SDK` with `inc` and `lib`
- `minhook-v1.3.3` with `include` and `src`

The plugin and generated UI folder appear under `build`. See [LICENSE](LICENSE) for licensing.

## Keyboard wardrobe controls

With Watches highlighted in Accessories, press Down to reach the added rows. Use Enter to open or save, the arrow keys to browse, and Esc or Backspace to go back. For keyboard navigation with both mods installed, use Too Much Baggage 1.9 and Glove Compartment 1.2 together.
