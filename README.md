# HomeSwap

An [Aroma](https://aroma.foryour.cafe) (WUPS) plugin that swaps the two screens **only in the Wii U Menu**: the Home shows on the TV and the Mii plaza shows on the GamePad. It starts active, with no button combo. Games and apps keep their normal screens, unlike a global screen swap.

## Install
1. Download `homeswap.wps` from the [latest release](https://github.com/orenatobr/homeswap/releases/latest).
2. Copy it to `wiiu/environments/aroma/plugins/` on the SD card.
3. Reboot the console and open the Home.

It needs the `MemoryMappingModule`, which comes with Aroma.

## Cycle the screens with X
In the Wii U Menu, **X** on the GamePad, a Pro Controller or a Classic Controller cycles three layouts, in this order:

| State | TV | GamePad |
|-------|----|---------|
| A (every boot starts here) | Home, streamed from the GamePad's own picture (the plugin swaps the screens) | Mii plaza |
| B | Mii plaza | Home (the original behavior) |
| C | Home, drawn by the menu for the TV (the menu's own X swap) | Mii plaza |

A -> B -> C -> A. In A the plugin hides X from the menu and swaps the screens itself. In B and C the plugin does not swap and lets X through, so the menu's own swap turns on (B -> C) and off (C -> A). One press reaches the plugin several times on the console, so presses less than 300 ms apart count as one. The state is not saved, so every boot starts in A. The Wii U Menu keeps its own swap across reboots, so at every menu start (boot, or back from a game) the plugin reads what the menu draws for each screen. If the menu is swapped, the plugin holds its own swap and presses X for the menu to undo it. Until it has read the screens, which normally takes a few seconds after the Home appears, X does nothing. If it cannot tell within 30 seconds it gives up, leaves the screens as they are and X works again. X is untouched in games, in other apps and while the plugin menu is open. X only moves the screens: the plugin never locks a controller.

## Settings
Open the Aroma plugin menu (L + Down + Minus). The only item is "Home on the TV (Wii U Menu only)". While that menu is open the swap is off, so the menu shows on its usual screens.

## How it works
The plugin hooks `VPADRead` (GamePad) and `KPADReadEx` (Pro and Classic Controller) to catch X (and hide it from the menu in state A) and `GX2CopyColorBufferToScanBuffer` to swap the TV and GamePad scan targets, but only when the running title is the Wii U Menu (`OSGetTitleID()` equals the title id from `_SYSGetSystemApplicationTitleId(SYSTEM_APP_ID_WII_U_MENU)`). Anti-aliased buffers are resolved first, as SwipSwapMe does. At menu start the same hook copies both screens to memory a few times a second and looks for two icons of the Home grid footer: the grid drawn for the GamePad means the menu is normal, drawn for the TV means it is swapped. The decision logic lives in `source/logic.h` and has a host test.

## Limits
- **Touch is untested.** The GamePad shows the plaza, so there is no cursor on the TV. Navigate the Home with the D-pad, the stick and the buttons. The Home reads touch as GamePad coordinates, so touching the GamePad may act on the matching spot of the TV, blind; nobody has checked this yet.
- **Audio** is not changed.
- If you also use SwipSwapMe, its swap combo stacks with this one: pressing it in the Home cancels the swap, pressing it again brings it back.
- State C relies on the menu's own X swap, which the plugin lets through when X leaves B and C. The full A, B, C cycle works on the author's console since v0.4.3.
- The start check looks for icons at fixed places of the Home grid, calibrated on one console. A menu that draws them elsewhere is never recognised: after 30 seconds the plugin gives up.

## Status
The author tested it on one console. Since v0.4.6 the plugin reads the screens at menu start instead of trusting a saved bit. On the console, two normal boots showed the streamed Home on the TV from the first Home frame, with no press sent. After a boot with the menu left swapped on purpose (a debug build), the plugin sent one press and had the streamed Home back about a second after the Home first appeared; during that second the TV showed the Home the menu draws for it. The release build then passed the real cases: a reboot from the third layout, and coming back from an app opened in it. The swap works in the Home, and opening a game, returning to the Home, pressing the HOME button inside a game, and opening the eShop and the browser from the Home all behave normally. Since v0.4.3 the whole X cycle (A, B, C and back to A) works there, with the GamePad controlling the Home in A and B and the Mii plaza in C. Touch is untested (see Limits).

Version notes: v0.3.0 made X lock the GamePad and kept the Home on the TV; that was a misreading and v0.3.1 went back to the screen swap. v0.4.0 added the third layout (C). v0.4.1 restarts the cycle in A every time the Wii U Menu starts, so a menu reopened after a game no longer inherits a stale layout. v0.4.3 counts a press once: on the console one X press reached the plugin three times, so the cycle ran A, B, C and ended in A again; presses less than 300 ms apart now count as one. Until v0.4.3 only the GamePad's X was read: an X on a Pro or Classic Controller went straight to the menu, so only two layouts showed. v0.4.4 runs those through the same cycle (validated with a Pro Controller; the Classic Controller was not tried). v0.4.5 saved a bit saying the menu was left swapped and pressed X 15 seconds after the start; v0.4.6 reads the screens instead. The full history is in the [CHANGELOG](CHANGELOG.md). The plugin also writes what it sees from the controllers (`seen_calls`, `seen_x_triggers`, `seen_pad_x_triggers`, `seen_x_state`, `seen_fix_presses`) to its config file `HomeSwap.json` on the SD card, to help check a console that misbehaves. Please open an issue if it misbehaves on your setup.

## Recovery
Turn the item off in the plugin menu, or delete `homeswap.wps` from the plugins folder.

## Build
```
docker build . -t homeswap_builder
docker run --rm -v "$PWD":/project homeswap_builder make
```
Build from an APFS/ext4 folder: `._*` files on exFAT break `docker build`.

Host test for the decision logic: `c++ -std=c++17 tests/logic_test.cpp -o /tmp/lt && /tmp/lt`.

## Credits and license
GPL-3.0. The screen swap and the anti-aliasing workaround follow [SwipSwapMe](https://github.com/Maschell/SwipSwapMe) by Maschell. The "only for one title" filter follows [Better Settings](https://github.com/Fangal-Airbag/Better-Settings) by Fangal.
