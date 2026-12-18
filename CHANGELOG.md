# Changelog

All notable changes to HomeSwap are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the versions follow [Semantic Versioning](https://semver.org/).

## [0.5.1] - 2026-12-18

### Fixed
- **X on a Pro, Classic Controller or Wii Remote moves the Home faster.** The menu's own swap used to wait for two screen readings, 250 ms apart, before the plugin pressed X for it. Measured on a console, that wait was 970 ms of the 1.5 s the move took; the menu's own animation took 513 ms. The plugin now keeps what it knows of the menu's layout: it reads it once at boot (reading only, nothing is pressed) and confirms it after each move, so the next X presses at once. A wrong guess is caught by the readings that follow and pressed again. Measured on the same console after the change: 25 ms from X to the press (was 970 ms) and 541 ms until the screens showed the new layout (was 513 ms). The player confirmed the Pro Controller feels right.

### Added
- A plugin menu item, "Pro/Wii Remote: the menu's own TV Home" (on by default). Off, the Pro, Classic Controller and Wii Remote use the plugin's swap like the GamePad: instant, with no press sent to the menu, but the TV always shows the GamePad's picture instead of the Home the menu draws for the TV.
- `seen_flip_to_press_ms` and `seen_press_to_layout_ms` in `HomeSwap.json`: the last move's wait before the press and the time until the screens showed the new layout.

## [0.5.0] - 2026-12-18

### Changed
- **Two places for the Home instead of three layouts, picked by the controller.** With the GamePad the Home goes to the TV as the streamed picture (the plugin swaps the screens) and X moves it to the GamePad. With a Pro Controller, a Classic Controller or a Wii Remote the Home goes to the TV through the menu's own swap, and X (on the Pro or Classic Controller, or the GamePad) moves it to the GamePad. The plugin notices a change of controller, at most once every 3 seconds, and moves the Home to the TV for the new one.
- **Nothing is changed at startup.** The place is saved in `HomeSwap.json` (`seen_home_at`, `seen_pad`) and read back at boot, so the Home is where it was after a shutdown or an app. The plugin sends no X at boot. Back from an app it checks once that the menu still has the layout the place needs.
- X is always hidden from the menu in the Home. When the menu's own swap has to change, the plugin presses X for it and reads the screens until the layout matches (the check of 0.4.6, now toward either layout).
- The plugin menu item now switches off everything in the Home, X included.

### Removed
- The third layout and the start check that forced the streamed Home at every menu start. `seen_x_state` in `HomeSwap.json` is replaced by `seen_home_at` and `seen_pad`.

### Not tried on hardware
- Detection of the Classic Controller and the Wii Remote, and the injected press toward the menu's own swap (the check of 0.4.6 only pressed toward the normal layout).

## [0.4.6] - 2026-12-17

### Changed
- **Every menu start begins with the streamed Home, whatever the screens were before.** The plugin now reads what the menu draws for each screen instead of trusting the bit that v0.4.5 saved. While the menu is swapped it holds its own swap and presses X for it, with no fixed 15 second wait. X does nothing until the screens have been read, or until the plugin gives up after 30 seconds. Checked on a console: two normal boots showed the streamed Home from the first Home frame, with no press sent. After a boot with the menu left swapped on purpose (a debug build), one press brought the streamed Home back about a second after the Home first appeared. With the release build, a reboot from the third layout and coming back from an app opened in it both ended in the streamed Home.

### Removed
- "Menu left swapped (fixed at next start)" in the plugin menu and the `menu_swapped` key. An old key left in `HomeSwap.json` is ignored.

### Added
- `seen_fix_presses` in `HomeSwap.json`, the number of presses the start check sent.

## [0.4.5] - 2026-12-16

### Fixed
- **The first screen layout is right again after a reboot in the third one.** The Wii U Menu keeps its own X swap across reboots. A reboot while in C started the plugin in A on top of a swapped menu: the TV showed the Mii plaza instead of the streamed Home, and pressing X could not fix it. The plugin now remembers that the menu was left swapped and presses X for it once, about 15 seconds after the menu starts. Until then X does nothing. This was present since 0.4.0. Checked on a console with a Pro Controller: after a reboot from C the TV first shows the Mii plaza, then the streamed Home comes back by itself. Opening an app from C and returning was not tried, and neither was the new menu item.

### Added
- "Menu left swapped (fixed at next start)" in the plugin menu, to recover by hand, and `menu_swapped` in `HomeSwap.json`.

## [0.4.4] - 2026-12-16

### Fixed
- **X on a Pro Controller or Classic Controller now runs the same three-layout cycle as the GamePad.** Until v0.4.3 the plugin only read the GamePad, so an X on those controllers went straight to the Wii U Menu. The menu swapped by itself while the plugin stayed in its first layout, and only two layouts showed. The cycle was checked with a Pro Controller. A reboot in C still started with the wrong layout (fixed in 0.4.5). The Classic Controller path was not tried on hardware.

### Added
- `seen_pad_x_triggers` in `HomeSwap.json`, the count of X presses read from a Pro or Classic Controller.

## [0.4.3] - 2026-11-26

### Fixed
- One X press on the console reached the plugin three times, so each press ran A, B, C and ended in A. Presses less than 300 ms apart now count once.

## [0.4.2] - 2026-11-26

Superseded by 0.4.3. It did not fix the X cycle.

### Changed
- The plugin owned every X press and drove the menu's swap itself.

## [0.4.1] - 2026-11-26

Superseded by 0.4.3. It did not fix the X cycle.

### Changed
- The X cycle restarts in A every time the Wii U Menu starts.

## [0.4.0] - 2026-11-26

### Added
- X cycles three layouts: A (plugin swap), B (original screens) and C (the menu's own swap).

## [0.3.1] - 2026-11-25

### Changed
- X switches the screen swap off and on again, and the GamePad keeps full control. This replaces the GamePad lock of 0.3.0.

## [0.3.0] - 2026-11-25

### Changed
- X muted the GamePad and kept the Home on the TV (a misreading of the request).

## [0.2.0] - 2026-11-07

### Added
- X toggles the swap in the Home, and X is hidden from the menu there.

### Changed
- The anti-aliasing scratch buffer is reused between frames.

## [0.1.0] - 2026-11-04

### Added
- The Home shows on the TV and the Mii plaza on the GamePad, only in the Wii U Menu.

[0.4.5]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.5
[0.4.4]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.4
[0.4.3]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.3
[0.4.2]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.2
[0.4.1]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.1
[0.4.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.0
[0.3.1]: https://github.com/orenatobr/homeswap/releases/tag/v0.3.1
[0.3.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.3.0
[0.2.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.2.0
[0.1.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.1.0
