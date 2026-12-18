<div align="center">

# Glove Compartment

Browse 237 pairs of gloves in the wardrobe, including hidden, story-exclusive and NPC styles, and save a choice for each outfit.

[**Download**](https://github.com/sjackp/glove-compartment/releases/latest) · [Install](#install) · [Guide](GUIDE.md) · [Changelog](CHANGELOG.md) · [Report a problem](#report-a-problem) · [Discord](https://discord.gg/H2VmPuv2kh) · [Fluxer](https://fluxer.gg/Z0qk4uIE)

</div>

---

## What you need

- GTA VI Xbox 1.0.2.1 (build `1794606036`).
- A working ViceHook installation.
- For controller support, a Vodka build whose input reader the mod can recognise. Keyboard controls are available through ViceHook. See the [tested setups](GUIDE.md#requirements-and-tested-setups).

## Install

1. Close the game and extract the [release ZIP](https://github.com/sjackp/glove-compartment/releases/latest).
2. Copy `Gloves.asi` and the entire `GlovesUI` folder into the `mods` folder beside `ViceHook.dll`.
3. Start the game and load a save.

To update, replace the plugin and UI folder and keep `Gloves.ini` to preserve your choices. If you use both wardrobe mods, pair Glove Compartment 1.2.3 with [Too Much Baggage 1.9.5](https://github.com/sjackp/Too-Much-Baggage/releases/tag/v1.9.5).

## Use it in the wardrobe

Open **Accessories** at a wardrobe. Highlight **Watches**, then press Down until **Gloves** is highlighted. If both mods are installed, **Stash Bags** comes first.

Select **Gloves** to browse. Use Left or Right to preview a pair and Up or Down to jump between styles. Select again to save or press Back to cancel. **Default** keeps the outfit’s own gloves. **No gloves** removes them.

On keyboard, use the arrow keys to move, **Enter** to select, and **Esc** or **Backspace** to go back. The [guide](GUIDE.md#how-to-use-it) has the Xbox and PlayStation controls.

## If something is wrong

- **Gloves is missing.** Start at **Watches** and move Down past **Stash Bags** if it’s installed. If the row is still missing, check `mods\ViceHook.log` for `Gloves 1.2.3: ready`.
- **The controller can’t reach the row.** Check `mods\ViceHook.log` after loading a save. `GameInput ready` includes the case where the reader was found by scan. If the log says `GameInput unavailable`, use the keyboard for the added row.

For other symptoms, see [known issues](GUIDE.md#known-issues).

## Report a problem

Start a post in **#feedback** on [Discord](https://discord.gg/H2VmPuv2kh) or [Fluxer](https://fluxer.gg/Z0qk4uIE), or open a [GitHub issue](https://github.com/sjackp/glove-compartment/issues).

Include the mod versions you installed, your runner and its version, ViceHook version, the controller you used, and the steps that reproduce the issue. Paste the relevant `Gloves` or `Stash Bag` lines from `mods\ViceHook.log` with your Windows username removed from file paths.

[Uninstall and saved choices](GUIDE.md#saves-and-uninstalling) · [Credits](GUIDE.md#credits) · [License](LICENSE)
