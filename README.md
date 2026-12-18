# HomeSwap

An [Aroma](https://aroma.foryour.cafe) (WUPS) plugin that moves the Home **only in the Wii U Menu**: it picks the screen for the Home by the controller you use, and X flips it. There is no button combo. Games and apps keep their normal screens, unlike a global screen swap.

## Install
1. Download `homeswap.wps` from the [latest release](https://github.com/orenatobr/homeswap/releases/latest).
2. Copy it to `wiiu/environments/aroma/plugins/` on the SD card.
3. Reboot the console and open the Home.

It needs the `MemoryMappingModule`, which comes with Aroma.

## Two places for the Home, picked by the controller
The plugin watches which controller you use in the Wii U Menu and puts the Home on the TV for it. **X** on the GamePad, a Pro Controller or a Classic Controller then moves the Home to the GamePad, and the next X moves it back.

| Controller in use | Home on the TV (the default) | After X |
|-------------------|------------------------------|---------|
| GamePad | TV: Home, streamed from the GamePad's own picture (the plugin swaps the screens). GamePad: Mii plaza | TV: Mii plaza. GamePad: Home |
| Pro, Classic or Wii Remote | TV: Home, drawn by the menu for the TV (the menu's own swap). GamePad: Mii plaza | TV: Mii plaza. GamePad: Home |

- **Nothing changes at startup.** The place is saved (`seen_home_at` and `seen_pad` in `HomeSwap.json`) and read back at boot, so after a shutdown or after an app the Home is where you left it. The plugin never presses a button at boot. Until a controller has been used there is no saved place and the menu shows what it remembers.
- **A change of controller moves the Home to the TV** for the new one, at most once every 3 seconds. Use the GamePad after the Pro Controller and the TV gets the streamed Home; use the Pro Controller after the GamePad and the menu's own swap takes over. Anything counts as use: a button, the touch screen, or a stick pushed well off centre.
- **X belongs to the plugin in the Home.** It is hidden from the menu, which would otherwise swap the screens by itself. When the Home needs the menu's own swap, the plugin reads what the menu draws for each screen and presses X for the menu until it matches. Coming back from an app it checks once that the menu still has the layout it needs.
- One X press reaches the plugin several times on the console, so presses less than 300 ms apart count as one. A Wii Remote has no X: it only counts as the controller in use. Press X on the GamePad (or a Pro Controller) to move the Home.
- X is untouched in games, in other apps and while the plugin menu is open. X only moves the screens: the plugin never locks a controller.

## Settings
Open the Aroma plugin menu (L + Down + Minus). Two items: "Home on the TV (Wii U Menu only)" turns the plugin off, and "Pro/Wii Remote: the menu's own TV Home" (on by default) picks how the Home gets to the TV for those controllers. Off, they use the plugin's swap like the GamePad: instant, but the TV always shows the GamePad's picture. While the menu is open the swap is off, so the Home shows on its usual screens.

## How it works
The plugin hooks `VPADRead` (GamePad) and `KPADReadEx` (Pro, Classic and Wii Remote) to see which controller is used and to catch X, and `GX2CopyColorBufferToScanBuffer` to swap the TV and GamePad scan targets, but only when the running title is the Wii U Menu (`OSGetTitleID()` equals the title id from `_SYSGetSystemApplicationTitleId(SYSTEM_APP_ID_WII_U_MENU)`). Anti-aliased buffers are resolved first, as SwipSwapMe does. When the menu has to be put in a layout, the same hook copies both screens to memory a few times a second and looks for two icons of the Home grid footer: the grid drawn for the GamePad means the menu is normal, drawn for the TV means it is swapped. If it cannot tell within 30 seconds it gives up and leaves the screens as they are. The decision logic lives in `source/logic.h` and has a host test.

## Limits
- **Touch is untested.** The GamePad shows the plaza, so there is no cursor on the TV. Navigate the Home with the D-pad, the stick and the buttons. The Home reads touch as GamePad coordinates, so touching the GamePad may act on the matching spot of the TV, blind; nobody has checked this yet.
- **Audio** is not changed.
- If you also use SwipSwapMe, its swap combo stacks with this one: pressing it in the Home cancels the swap, pressing it again brings it back.
- The Home on the TV for a Pro Controller, a Classic Controller or a Wii Remote relies on the menu's own X swap, which the plugin presses for the menu. Switching between the GamePad and those controllers moves the Home in about half a second once the plugin knows the menu's layout (it reads it at boot), the time the menu's own animation takes.
- The layout check looks for icons at fixed places of the Home grid, calibrated on one console. A menu that draws them elsewhere is never recognised: after 30 seconds the plugin gives up.
- A menu left swapped by an older version stays swapped until the plugin presses X for it, which happens when a controller is first used.
- The Classic Controller and the Wii Remote have not been tried on hardware.

## Status
v0.5.0 replaces the three layouts of v0.4.x with two places for the Home chosen by the controller, and drops the start check that forced the streamed Home at every menu start. The decision logic has a host test. The controller detection and the new X press toward the menu's own swap are checked on a console in the release notes of the version that carries them; see the [CHANGELOG](CHANGELOG.md) for what was and was not tried.

Version notes: v0.3.0 made X lock the GamePad and kept the Home on the TV; that was a misreading and v0.3.1 went back to the screen swap. v0.4.0 added a third layout. v0.4.3 counts a press once: on the console one X press reached the plugin three times; presses less than 300 ms apart now count as one. v0.4.4 read X on a Pro or Classic Controller. v0.4.5 and v0.4.6 forced the streamed Home at every menu start; v0.5.0 no longer does. The full history is in the [CHANGELOG](CHANGELOG.md). The plugin also writes what it sees from the controllers (`seen_calls`, `seen_x_triggers`, `seen_pad_x_triggers`, `seen_home_at`, `seen_pad`, `seen_fix_presses`, `seen_flip_to_press_ms`, `seen_press_to_layout_ms`) to its config file `HomeSwap.json` on the SD card, to help check a console that misbehaves. Please open an issue if it misbehaves on your setup.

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
