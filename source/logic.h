#pragma once
#include <cstdint>

// GX2 scan targets (values checked against wut with static_assert in main.cpp).
constexpr uint32_t kScanTV  = 1u << 0;
constexpr uint32_t kScanDRC = 1u << 2;

// GamePad X button (value checked against wut with static_assert in main.cpp).
constexpr uint32_t kButtonX = 0x2000;

// X on a Pro or Classic Controller, read through KPAD (checked against wut in main.cpp).
constexpr uint32_t kKpadButtonX = 0x0008;

// The menu draws the grid for the GamePad normally and for the TV when swapped.
enum class Layout : uint8_t { Unknown, Normal, Swapped };

// What the player is using: the GamePad, or any other controller (Pro, Classic, Wii Remote).
enum class Pad : uint8_t { None, GamePad, Other };

// Where the Home is. Two states, picked by the controller; X flips between them.
//   OnTv      with the GamePad: the plugin swaps the scan targets, so the TV streams the Home as the
//                               GamePad draws it and the GamePad shows the Mii plaza.
//   OnTv      with any other:   the menu's own swap (its X): the TV shows the Home the menu draws for
//                               it and the GamePad shows the Mii plaza.
//   OnGamePad (either):         original screens: Home on the GamePad, Mii plaza on the TV.
//   Untouched:                  no controller seen yet since the console booted: nothing is changed.
enum class HomeAt : uint8_t { Untouched, OnTv, OnGamePad };

// A change of controller moves the Home at most this often, so two devices in use at once do not
// make the screens flip back and forth.
constexpr uint64_t kPadSwitchMs = 3000;

// One physical X press reaches the plugin several times (every reader of the GamePad gets the
// same trigger, so a single press counts three times on the console). Presses closer than this
// are the same press.
constexpr uint64_t kPressDebounceMs = 300;

struct HomeState {
    Pad pad          = Pad::None;
    HomeAt at        = HomeAt::Untouched;
    uint64_t changed = 0; // when the controller last changed
    uint64_t lastPress = 0;
    bool havePress   = false;
    // The Home on the TV for a Pro, Classic or Wii Remote comes from the menu's own swap (true), or from
    // the plugin's swap like the GamePad's (false: instant, but always the GamePad's picture).
    bool nativeOnOther = true;
};

// In the Wii U Menu, enabled, with the config menu closed, the plugin owns the controllers' X and
// the screens.
inline bool isOurs(bool enabled, bool configOpen, bool inHome)
{
    return enabled && !configOpen && inHome;
}

// The swap only runs when the plugin is ours and the Home is on the TV with the GamePad in use.
inline bool shouldSwap(bool ours, const HomeState &h)
{
    return ours && h.at == HomeAt::OnTv && (h.pad == Pad::GamePad || (h.pad == Pad::Other && !h.nativeOnOther));
}

// What the menu has to draw for the Home to be where the state says; Unknown: leave it alone.
inline Layout wantedLayout(const HomeState &h)
{
    if (h.at == HomeAt::Untouched) {
        return Layout::Unknown;
    }
    return h.at == HomeAt::OnTv && h.pad == Pad::Other && h.nativeOnOther ? Layout::Swapped : Layout::Normal;
}

// A controller was used. When it is not the one in use, the Home goes to the TV for it, unless the
// controller changed a moment ago. Returns true when the state changed.
inline bool padSeen(HomeState &h, Pad seen, uint64_t nowMs)
{
    if (seen == Pad::None || seen == h.pad) {
        return false;
    }
    if (h.pad != Pad::None && nowMs - h.changed < kPadSwitchMs) {
        return false;
    }
    h.pad     = seen;
    h.at      = HomeAt::OnTv;
    h.changed = nowMs;
    return true;
}

inline void hideButton(uint32_t button, uint32_t &hold, uint32_t &trigger, uint32_t &release)
{
    hold &= ~button;
    trigger &= ~button;
    release &= ~button;
}

// Feeds one sample's X through (xButton is that controller's X bit). In the Home X never reaches the
// menu, which would swap the screens by itself behind the plugin's back. A fresh press flips the
// Home between the TV and the GamePad; copies of it inside the debounce window count once. Returns
// true when the state flipped.
inline bool trackX(HomeState &h, uint64_t nowMs, bool ours, uint32_t &hold, uint32_t &trigger, uint32_t &release, uint32_t xButton)
{
    if (!ours) {
        return false;
    }
    bool flipped = false;
    if ((trigger & xButton) && (!h.havePress || nowMs - h.lastPress >= kPressDebounceMs)) {
        h.havePress = true;
        h.lastPress = nowMs;
        h.at        = h.at == HomeAt::OnGamePad ? HomeAt::OnTv : HomeAt::OnGamePad;
        flipped     = true;
    }
    hideButton(xButton, hold, trigger, release);
    return flipped;
}

// The Wii U Menu keeps its own X swap across reboots and app launches. When the Home has to be
// somewhere that needs the menu in one layout, the plugin looks at what the menu draws and, while
// it is not the layout wanted, presses X for it on the GamePad samples.

// Two icons of the Home grid's footer, on a 160x90 grid over the screen.
constexpr uint32_t kGridOrangeX = 70, kGridBlueX = 90, kGridY = 82;
constexpr uint32_t kGridOrange = 0xFFAC00, kGridBlue = 0x0059FF;
constexpr int kColourTolerance = 32; // per channel

// pixel is RGBA8 read as one big-endian word (0xRRGGBBAA); rgb is 0xRRGGBB.
inline bool nearColour(uint32_t pixel, uint32_t rgb)
{
    for (int shift = 0; shift < 24; shift += 8) {
        const int seen = (int) ((pixel >> (shift + 8)) & 0xFF);
        const int want = (int) ((rgb >> shift) & 0xFF);
        if (seen < want - kColourTolerance || seen > want + kColourTolerance) {
            return false;
        }
    }
    return true;
}

inline bool isHomeGrid(uint32_t orangePixel, uint32_t bluePixel)
{
    return nearColour(orangePixel, kGridOrange) && nearColour(bluePixel, kGridBlue);
}

inline Layout layoutOf(bool gridOnTv, bool gridOnDrc)
{
    if (gridOnTv == gridOnDrc) {
        return Layout::Unknown; // loading, mid animation, or some other screen
    }
    return gridOnDrc ? Layout::Normal : Layout::Swapped;
}

constexpr uint64_t kSampleMs       = 250;
constexpr uint64_t kPressSettleMs  = 2500;  // the menu's swap animation takes under 2 s
constexpr uint64_t kSyncGiveUpMs   = 30000;
constexpr uint32_t kMaxPresses     = 4;     // the menu ignores X while it loads
constexpr uint32_t kPressHoldReads = 8;     // reads with X down, the trigger read included

enum class Inject : uint8_t { None, Press, Hold, Release };

struct LayoutSync {
    Layout want          = Layout::Unknown; // the layout the menu has to draw
    Layout known         = Layout::Unknown; // what the menu is known to draw; Unknown while a press moves it
    bool readOnly        = false;           // only learn what the menu draws, never press
    bool active          = false;
    bool started         = false;
    uint64_t start       = 0;
    uint64_t settleUntil = 0;
    Layout last          = Layout::Unknown; // previous reading used for a decision
    bool swapped         = false;           // what the latest definite reading says
    bool pressWanted     = false;
    uint32_t reads       = 0;               // reads of the press going out, 0 when none is
    uint32_t presses     = 0;
};

// Starts (or retargets) the check. A press already going out finishes, and the pause for the menu's
// animation still counts for the readings. readOnly only learns what the menu draws (used at boot,
// when nothing may change).
inline void syncStart(LayoutSync &s, Layout want, bool readOnly = false)
{
    s.want        = want;
    s.readOnly    = readOnly;
    s.active      = want != Layout::Unknown;
    s.started     = false;
    s.last        = Layout::Unknown;
    s.pressWanted = false;
    s.presses     = 0;
    // The menu is known to draw the other layout: press now instead of reading it twice first. If the
    // guess is wrong the readings that follow notice it and press again. A press going out blocks
    // this (known is Unknown then), so no press goes into a moving menu.
    if (s.active && !readOnly && s.known != Layout::Unknown && s.known != want) {
        s.pressWanted = true;
    }
}

// Takes one reading of the screens. Two equal readings in a row decide.
inline void syncSaw(LayoutSync &s, Layout seen, uint64_t nowMs)
{
    if (!s.active) {
        return;
    }
    if (!s.started) {
        s.started = true;
        s.start   = nowMs;
    }
    if (seen != Layout::Unknown) {
        s.swapped = seen == Layout::Swapped;
    }
    if (nowMs - s.start >= kSyncGiveUpMs) {
        s.active      = false;
        s.pressWanted = false;
        s.known       = Layout::Unknown;
        return;
    }
    // The first reading of the wanted layout confirms it, even inside the pause for the animation
    // (it lands about half a second after the press), so the next X does not wait out the pause.
    if (seen == s.want && s.reads == 0 && !s.pressWanted) {
        s.known = seen;
    }
    if (s.pressWanted || s.reads > 0 || nowMs < s.settleUntil) {
        return;
    }
    const bool twice = seen == s.last;
    s.last           = seen;
    if (!twice || seen == Layout::Unknown) {
        return;
    }
    if (seen != s.want && s.presses < kMaxPresses && !s.readOnly) {
        s.pressWanted = true;
    } else {
        s.active = false;
        s.known  = s.readOnly || seen == s.want ? seen : Layout::Unknown;
    }
}

// Call once per successful GamePad read in the Home. Says what to add to the samples of that read.
inline Inject syncStep(LayoutSync &s, uint64_t nowMs)
{
    if (s.pressWanted) {
        s.pressWanted = false;
        s.presses++;
        s.reads = 1;
        s.known = Layout::Unknown; // the menu starts to move
        return Inject::Press;
    }
    if (s.reads == 0) {
        return Inject::None;
    }
    if (s.reads < kPressHoldReads) {
        s.reads++;
        return Inject::Hold;
    }
    s.reads       = 0;
    s.settleUntil = nowMs + kPressSettleMs;
    s.last        = Layout::Unknown;
    return Inject::Release;
}

// While the menu is swapped a plugin swap on top would put the Mii plaza on the TV.
inline bool syncHoldsSwap(const LayoutSync &s)
{
    return s.active && s.swapped;
}

inline void applyInject(Inject inject, uint32_t &hold, uint32_t &trigger, uint32_t &release)
{
    switch (inject) {
    case Inject::Press:
        hold |= kButtonX;
        trigger |= kButtonX;
        break;
    case Inject::Hold:
        hold |= kButtonX;
        break;
    case Inject::Release:
        release |= kButtonX;
        break;
    case Inject::None:
        break;
    }
}

// TV <-> GamePad when swapping; any other target (or no swap) is left as is.
inline uint32_t swappedTarget(bool swap, uint32_t target)
{
    if (!swap) {
        return target;
    }
    if (target == kScanTV) {
        return kScanDRC;
    }
    if (target == kScanDRC) {
        return kScanTV;
    }
    return target;
}

// The AA scratch buffer is kept between frames. It can serve a request that is not bigger
// and not more strictly aligned (alignments are powers of two). Nothing allocated yet: no.
inline bool canReuseScratch(uint32_t haveSize, uint32_t haveAlign, uint32_t needSize, uint32_t needAlign)
{
    return haveSize != 0 && haveSize >= needSize && haveAlign >= needAlign;
}
