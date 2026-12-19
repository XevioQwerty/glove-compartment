# Changelog

## v1.2.4

- Gloves no longer disappear when you leave the wardrobe in an outfit whose preview wears shades.
- Putting on a hat, glasses, mask, headgear or body armor keeps your gloves. This includes Lucia losing her jacket to body armor.
- Fixes "outfit not ready" at the Chapter 3 safehouse, where the wardrobe character stands a little further from you.
- LARP City: adds keyboard and controller support for the row. The controller no longer jumps to the top or gets stuck. This needs LARP to read the controller through SDL (see the guide).

Your saved choices in `Gloves.ini` carry over.

## v1.2.3

Fixes a wardrobe compatibility issue where Gloves could refuse to open and Stash Bags could fail to preview or save. The mods now retry with smaller reads if the full wardrobe character pool cannot be read. Thanks to Patu and Wango for testing.

## v1.2.2

Fixes controller navigation after the Vodka update of 18 Dec 2026. Older versions recognised the controller reader in only three exact Vodka builds, so on the new build the controller could not reach the added rows. When the build is not in its list, the mod now finds the reader by its shape, so new Vodka builds work as long as the reader keeps the same layout. It logs `GameInput ready (reader found by scan)` when it does. Keyboard behaviour is unchanged. The same fix ships in Too Much Baggage 1.9.4; use both updated together.

## v1.2.1

Fixes keyboard navigation in the wardrobe rows. A key held for about a tenth of a second counted as a second press, so Down from Watches skipped the Stash Bags row, Up skipped back to Watches, and gloves were skipped while cycling. One press now moves one step. The same fix ships in Too Much Baggage 1.9.3; use both updated together. Controller behaviour is unchanged.

## v1.2

Adds keyboard navigation to the wardrobe row and lets the row load without a controller or a recognized GameInput build. Supported controller controls remain available.

## v1.0.0

Adds a Gloves row under Accessories, on-demand streaming, live previews and outfit-specific selections for Jason and Lucia.
