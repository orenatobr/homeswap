#pragma once
#include <cstdint>

// GX2 scan targets (values checked against wut with static_assert in main.cpp).
constexpr uint32_t kScanTV  = 1u << 0;
constexpr uint32_t kScanDRC = 1u << 2;

// GamePad X button (value checked against wut with static_assert in main.cpp).
constexpr uint32_t kButtonX = 0x2000;

// X on a Pro or Classic Controller, read through KPAD (checked against wut in main.cpp).
constexpr uint32_t kKpadButtonX = 0x0008;

// What X does in the Wii U Menu. Each press moves to the next state: A -> B -> C -> A.
//   PluginSwap (A): the plugin swaps the scan targets, so the TV streams the Home as the GamePad
//                   draws it and the GamePad shows the Mii plaza.
//   Original   (B): no swap; the TV shows the Mii plaza and the GamePad shows the Home.
//   NativeSwap (C): no plugin swap; the menu swaps by itself (its own X), so the TV shows the Home
//                   as the menu draws it for the TV and the GamePad shows the Mii plaza.
enum class XState : uint8_t { PluginSwap, Original, NativeSwap };

inline XState nextXState(XState state)
{
    switch (state) {
    case XState::PluginSwap: return XState::Original;
    case XState::Original:   return XState::NativeSwap;
    case XState::NativeSwap: return XState::PluginSwap;
    }
    return XState::PluginSwap;
}

// The swap only runs in the Wii U Menu, in state A, and never while the Aroma config menu is open.
inline bool shouldSwap(bool enabled, bool configOpen, bool inHome, XState state)
{
    return enabled && !configOpen && inHome && state == XState::PluginSwap;
}

// In the Wii U Menu, with the config menu closed, X belongs to the plugin.
inline bool xIsOurs(bool inHome, bool configOpen)
{
    return inHome && !configOpen;
}

// One physical X press reaches the plugin several times (every reader of the GamePad gets the
// same trigger, so a single press counts three times on the console). Presses closer than this
// are the same press.
constexpr uint64_t kPressDebounceMs = 300;

// The X state, when the last press was counted, and what to do with the X of that press.
struct XTracker {
    XState state       = XState::PluginSwap;
    uint64_t lastPress = 0;
    bool havePress     = false;
    bool passToMenu    = false;
};

// Feeds one controller sample through the tracker; xButton is that controller's X bit. A fresh X press moves the state on once. Leaving
// A the plugin handles the press and hides X from the menu; leaving B or C the press is passed on,
// so the menu runs its own swap. The decision holds for every copy, hold and release of that
// press. Anywhere X is not ours, nothing changes.
inline void trackX(XTracker &t, uint64_t nowMs, bool inHome, bool configOpen, uint32_t &hold, uint32_t &trigger, uint32_t &release, uint32_t xButton = kButtonX)
{
    if (!xIsOurs(inHome, configOpen)) {
        return;
    }
    if ((trigger & xButton) && (!t.havePress || nowMs - t.lastPress >= kPressDebounceMs)) {
        t.havePress  = true;
        t.lastPress  = nowMs;
        t.passToMenu = t.state != XState::PluginSwap;
        t.state      = nextXState(t.state);
    }
    if (!t.passToMenu) {
        hold &= ~xButton;
        trigger &= ~xButton;
        release &= ~xButton;
    }
}

inline void hideButton(uint32_t button, uint32_t &hold, uint32_t &trigger, uint32_t &release)
{
    hold &= ~button;
    trigger &= ~button;
    release &= ~button;
}

// The Wii U Menu keeps its own X swap across reboots, while the plugin starts in A, which needs
// the menu unswapped. So at every menu start the plugin looks at what the menu draws and, while it
// sees the menu swapped, presses X for it on the GamePad samples.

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

// The menu draws the grid for the GamePad normally and for the TV when swapped.
enum class Layout : uint8_t { Unknown, Normal, Swapped };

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
        return;
    }
    if (s.pressWanted || s.reads > 0 || nowMs < s.settleUntil) {
        return;
    }
    const bool twice = seen == s.last;
    s.last           = seen;
    if (!twice || seen == Layout::Unknown) {
        return;
    }
    if (seen == Layout::Swapped && s.presses < kMaxPresses) {
        s.pressWanted = true;
    } else {
        s.active = false;
    }
}

// Call once per successful GamePad read in the Home. Says what to add to the samples of that read.
inline Inject syncStep(LayoutSync &s, uint64_t nowMs)
{
    if (s.pressWanted) {
        s.pressWanted = false;
        s.presses++;
        s.reads = 1;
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

// While the check runs the user's X is dropped, so it cannot flip the menu under it.
inline bool syncOwnsX(const LayoutSync &s)
{
    return s.active;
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
