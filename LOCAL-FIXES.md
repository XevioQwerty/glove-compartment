# Local fix notes: Glove Compartment

Based on [sjackp’s Glove Compartment](https://github.com/sjackp/glove-compartment) 1.2.4. These notes describe a local fix for GTA VI on VODKA. The fork itself still has the original mod code.

## What changed locally

- **Wardrobe preview:** If VODKA can’t read the wardrobe character in one pass, the mod retries in smaller chunks. It still checks that it found the right character before applying the preview.
- **Gloves reset after an outfit edit:** A confirmed glove choice carries over when changing an accessory (for example, a watch) produces a new outfit. The new outfit must settle before the choice is saved. Browsing a preview doesn’t save it, and an existing glove choice for the destination outfit is left alone.
- **Same loader:** The local build still uses ViceHook. It isn’t a VISE or ScriptHook VI port.

## Verification and availability

The local outfit-persistence regression tests passed. Bayline installed and uninstalled the local ZIP in a disposable runner; that checks packaging, not the final in-game watch-change behavior.

There’s no patched download or source diff here. The upstream license reserves rights to its original code and content.
