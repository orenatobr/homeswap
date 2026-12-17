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
// Returns true when a fresh press was handed to the menu, so the menu's swap flipped.
inline bool trackX(XTracker &t, uint64_t nowMs, bool inHome, bool configOpen, uint32_t &hold, uint32_t &trigger, uint32_t &release, uint32_t xButton = kButtonX)
{
    if (!xIsOurs(inHome, configOpen)) {
        return false;
    }
    bool handedToMenu = false;
    if ((trigger & xButton) && (!t.havePress || nowMs - t.lastPress >= kPressDebounceMs)) {
        t.havePress  = true;
        t.lastPress  = nowMs;
        t.passToMenu = t.state != XState::PluginSwap;
        t.state      = nextXState(t.state);
        handedToMenu = t.passToMenu;
    }
    if (!t.passToMenu) {
        hold &= ~xButton;
        trigger &= ~xButton;
        release &= ~xButton;
    }
    return handedToMenu;
}

inline void hideButton(uint32_t button, uint32_t &hold, uint32_t &trigger, uint32_t &release)
{
    hold &= ~button;
    trigger &= ~button;
    release &= ~button;
}

// The Wii U Menu keeps its own X swap across reboots, while the plugin starts in A, which needs
// the menu unswapped. So when the menu was left swapped, the plugin presses X for it once, on the
// GamePad samples. The delay lets the menu finish loading before it gets the press: on a console
// a press sent 15 s after the menu starts works, and one sent at 5 s did not fix the layout.
constexpr uint64_t kRestoreDelayMs   = 15000;
constexpr uint32_t kRestoreHoldReads = 8; // reads with X down, the trigger read included

struct MenuRestore {
    bool pending   = false;
    bool haveStart = false;
    uint64_t start = 0;
    uint32_t reads = 0;
};

enum class Inject : uint8_t { None, Press, Hold, Release };

// Call once per successful GamePad read in the Home. Says what to add to the samples of that read.
inline Inject restoreStep(MenuRestore &r, uint64_t nowMs)
{
    if (!r.pending) {
        return Inject::None;
    }
    if (!r.haveStart) {
        r.haveStart = true;
        r.start     = nowMs;
    }
    if (nowMs - r.start < kRestoreDelayMs) {
        return Inject::None;
    }
    if (r.reads == kRestoreHoldReads) {
        r.pending = false;
        return Inject::Release;
    }
    return r.reads++ == 0 ? Inject::Press : Inject::Hold;
}

// While the restore is running the user's X is dropped, so it cannot flip the menu in between.
// Before the first GamePad read it is not: without a GamePad there is nothing to restore with.
inline bool restoreOwnsX(const MenuRestore &r)
{
    return r.pending && r.haveStart;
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
