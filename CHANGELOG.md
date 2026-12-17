# Changelog

All notable changes to HomeSwap are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the versions follow [Semantic Versioning](https://semver.org/).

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
