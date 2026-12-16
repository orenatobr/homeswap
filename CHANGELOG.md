# Changelog

All notable changes to HomeSwap are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the versions follow [Semantic Versioning](https://semver.org/).

## [0.4.4] - 2026-12-16

### Fixed
- **X on a Pro Controller or Classic Controller now runs the same three-layout cycle as the GamePad.** Until v0.4.3 the plugin only read the GamePad, so an X on those controllers went straight to the Wii U Menu. The menu swapped by itself while the plugin stayed in its first layout, and only two layouts showed. Validated on a console with a Pro Controller: A, B, C and back to A. The Classic Controller path is the same code but was not tried on hardware.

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

[0.4.4]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.4
[0.4.3]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.3
[0.4.2]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.2
[0.4.1]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.1
[0.4.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.4.0
[0.3.1]: https://github.com/orenatobr/homeswap/releases/tag/v0.3.1
[0.3.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.3.0
[0.2.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.2.0
[0.1.0]: https://github.com/orenatobr/homeswap/releases/tag/v0.1.0
