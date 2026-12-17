#include "../source/logic.h"
#include <cassert>
#include <initializer_list>

int main()
{
    // The plugin swaps only in state A, in the Home, enabled, with the config menu closed.
    assert(shouldSwap(true, false, true, XState::PluginSwap));
    assert(!shouldSwap(false, false, true, XState::PluginSwap)); // plugin disabled
    assert(!shouldSwap(true, true, true, XState::PluginSwap));   // Aroma config menu open
    assert(!shouldSwap(true, false, false, XState::PluginSwap)); // game or other app
    assert(!shouldSwap(true, false, true, XState::Original));    // B: original screens
    assert(!shouldSwap(true, false, true, XState::NativeSwap));  // C: the menu swaps by itself

    assert(swappedTarget(true, kScanTV) == kScanDRC);
    assert(swappedTarget(true, kScanDRC) == kScanTV);
    assert(swappedTarget(false, kScanTV) == kScanTV);
    assert(swappedTarget(false, kScanDRC) == kScanDRC);
    assert(swappedTarget(true, kScanTV | kScanDRC) == (kScanTV | kScanDRC)); // combined targets untouched

    // X cycles A -> B -> C -> A.
    assert(nextXState(XState::PluginSwap) == XState::Original);
    assert(nextXState(XState::Original) == XState::NativeSwap);
    assert(nextXState(XState::NativeSwap) == XState::PluginSwap);

    // One physical press reaches the plugin several times (every reader of the GamePad gets the
    // same trigger). The copies arrive within a few milliseconds and must move the state once.
    {
        XTracker t;
        for (int copy = 0; copy < 3; copy++) {
            uint32_t hold = kButtonX | 0x1, trigger = kButtonX, release = 0;
            trackX(t, 1000 + copy, true, false, hold, trigger, release);
            assert(!(hold & kButtonX) && !(trigger & kButtonX)); // A: hidden from the menu
            assert(hold & 0x1);                                  // other buttons pass
        }
        assert(t.state == XState::Original);                     // A -> B, once
        uint32_t hold = kButtonX, trigger = 0, release = 0;      // still held
        trackX(t, 1100, true, false, hold, trigger, release);
        assert(hold == 0);
        hold = 0; trigger = 0; release = kButtonX;               // let go
        trackX(t, 1200, true, false, hold, trigger, release);
        assert(release == 0 && t.state == XState::Original);
    }

    // Next presses (well apart): B -> C and C -> A pass X on, so the menu runs its own swap, and
    // every copy of the press, plus its hold and release, is passed the same way.
    {
        XTracker t{XState::Original, 0, false, false};
        for (int press = 0; press < 2; press++) {
            const uint64_t at = 5000 + 1000 * press;
            for (int copy = 0; copy < 3; copy++) {
                uint32_t hold = kButtonX, trigger = kButtonX, release = 0;
                trackX(t, at + copy, true, false, hold, trigger, release);
                assert(hold == kButtonX && trigger == kButtonX);
            }
            uint32_t hold = kButtonX, trigger = 0, release = 0;
            trackX(t, at + 100, true, false, hold, trigger, release);
            assert(hold == kButtonX);
            hold = 0; trigger = 0; release = kButtonX;
            trackX(t, at + 200, true, false, hold, trigger, release);
            assert(release == kButtonX);
        }
        assert(t.state == XState::PluginSwap);                   // B -> C -> A
    }

    // A second press inside the debounce window is the same press: no state change.
    {
        XTracker t;
        uint32_t hold = kButtonX, trigger = kButtonX, release = 0;
        trackX(t, 1000, true, false, hold, trigger, release);
        hold = kButtonX; trigger = kButtonX; release = 0;
        trackX(t, 1000 + kPressDebounceMs - 1, true, false, hold, trigger, release);
        assert(t.state == XState::Original);
        hold = kButtonX; trigger = kButtonX; release = 0;
        trackX(t, 1000 + kPressDebounceMs, true, false, hold, trigger, release);
        assert(t.state == XState::NativeSwap);
    }

    // Other buttons and the idle frame change nothing.
    {
        XTracker t;
        uint32_t hold = 0x1, trigger = 0x1, release = 0;
        trackX(t, 0, true, false, hold, trigger, release);
        assert(t.state == XState::PluginSwap && hold == 0x1 && trigger == 0x1);
        hold = 0; trigger = 0;
        trackX(t, 0, true, false, hold, trigger, release);
        assert(t.state == XState::PluginSwap);
    }

    // Outside the Home, or with the config menu open, X is untouched and the state stays.
    {
        XTracker t;
        uint32_t hold = kButtonX, trigger = kButtonX, release = 0;
        trackX(t, 0, false, false, hold, trigger, release);      // game or other app
        assert(t.state == XState::PluginSwap && hold == kButtonX && trigger == kButtonX);
        trackX(t, 0, true, true, hold, trigger, release);        // config menu open
        assert(t.state == XState::PluginSwap && hold == kButtonX && trigger == kButtonX);
    }

    // A Pro or Classic Controller reports X in its own bit. It drives the same cycle, so a press
    // there cannot make the menu swap behind the plugin's back (which left only two layouts).
    {
        XTracker t;
        const XState expected[] = {XState::Original, XState::NativeSwap, XState::PluginSwap};
        for (int press = 0; press < 3; press++) {
            uint32_t hold = kKpadButtonX, trigger = kKpadButtonX, release = 0;
            trackX(t, 1000 * press, true, false, hold, trigger, release, kKpadButtonX);
            assert(t.state == expected[press]);
            assert((trigger == 0) == (press == 0)); // hidden leaving A, passed leaving B and C
        }
        uint32_t hold = kButtonX, trigger = kButtonX, release = 0; // the GamePad's bit means nothing here
        trackX(t, 9000, true, false, hold, trigger, release, kKpadButtonX);
        assert(t.state == XState::PluginSwap && trigger == kButtonX);
    }

    // The Home grid is recognised by two icons of its footer, whatever the shade the screen gives.
    assert(isHomeGrid(0xFFAC00FF, 0x0059FFFF));
    assert(isHomeGrid(0xF0B810FF, 0x1060F0FF));      // a little off still counts
    assert(!isHomeGrid(0xFFAC00FF, 0xDEDEDEFF));     // one icon alone does not
    assert(!isHomeGrid(0xDEDEDEFF, 0x0059FFFF));
    assert(!isHomeGrid(0xC1CFCBFF, 0xDFECEBFF));     // the Mii plaza

    // Normal: the menu draws the grid for the GamePad. Swapped: it draws it for the TV.
    assert(layoutOf(false, true) == Layout::Normal);
    assert(layoutOf(true, false) == Layout::Swapped);
    assert(layoutOf(false, false) == Layout::Unknown); // loading, or mid animation
    assert(layoutOf(true, true) == Layout::Unknown);

    // Nothing runs unless the menu has just started.
    {
        LayoutSync idle;
        syncSaw(idle, Layout::Swapped, 0);
        assert(syncStep(idle, 0) == Inject::None && !syncOwnsX(idle) && !syncHoldsSwap(idle));
    }

    // A normal start: two readings in a row end it, and no X is ever sent.
    {
        LayoutSync s{true};
        syncSaw(s, Layout::Unknown, 0);
        syncSaw(s, Layout::Normal, 250);
        assert(syncOwnsX(s));
        syncSaw(s, Layout::Normal, 500);
        assert(!s.active && !syncOwnsX(s) && syncStep(s, 600) == Inject::None);
    }

    // A swapped start: two readings, one press (press, hold, release), a pause for the menu to
    // animate, then it is read again.
    {
        LayoutSync s{true};
        syncSaw(s, Layout::Swapped, 0);
        assert(syncHoldsSwap(s));                        // the TV keeps the Home meanwhile
        assert(syncStep(s, 10) == Inject::None);         // once is not enough
        syncSaw(s, Layout::Swapped, 250);
        assert(syncStep(s, 260) == Inject::Press);
        for (uint32_t i = 1; i < kPressHoldReads; i++) {
            assert(syncStep(s, 260 + i) == Inject::Hold);
        }
        assert(syncStep(s, 400) == Inject::Release);
        syncSaw(s, Layout::Swapped, 500);                // still animating: ignored
        syncSaw(s, Layout::Swapped, 750);
        assert(syncStep(s, 760) == Inject::None);
        syncSaw(s, Layout::Normal, 800);                 // the swap shows: stop holding ours
        assert(!syncHoldsSwap(s));
        syncSaw(s, Layout::Normal, 400 + kPressSettleMs);
        syncSaw(s, Layout::Normal, 400 + kPressSettleMs + 250);
        assert(!s.active && s.presses == 1);
    }

    // A menu that ignores the press gets it again, a few times at most.
    {
        LayoutSync s{true};
        uint64_t now = 0;
        for (int i = 0; i < 200 && s.active; i++, now += kSampleMs) {
            syncSaw(s, Layout::Swapped, now);
            while (syncStep(s, now) != Inject::None && s.reads > 0) {
            }
        }
        assert(!s.active && s.presses == kMaxPresses);
    }

    // A screen that is never recognised ends the check, so X is not held back for good.
    {
        LayoutSync s{true};
        syncSaw(s, Layout::Unknown, 100);
        syncSaw(s, Layout::Unknown, 100 + kSyncGiveUpMs - 1);
        assert(s.active);
        syncSaw(s, Layout::Unknown, 100 + kSyncGiveUpMs);
        assert(!s.active);
    }

    // A press that never went out (GamePad off) is dropped with the check, not sent later.
    {
        LayoutSync s{true};
        syncSaw(s, Layout::Swapped, 0);
        syncSaw(s, Layout::Swapped, 250);
        syncSaw(s, Layout::Swapped, kSyncGiveUpMs);
        assert(!s.active && syncStep(s, kSyncGiveUpMs + 1) == Inject::None);
    }

    // What each step does to a sample; other buttons are left alone.
    {
        uint32_t hold = 0x1, trigger = 0, release = 0;
        applyInject(Inject::Press, hold, trigger, release);
        assert(hold == (0x1 | kButtonX) && trigger == kButtonX && release == 0);
        hold = 0; trigger = 0;
        applyInject(Inject::Hold, hold, trigger, release);
        assert(hold == kButtonX && trigger == 0 && release == 0);
        hold = 0;
        applyInject(Inject::Release, hold, trigger, release);
        assert(hold == 0 && trigger == 0 && release == kButtonX);
        release = 0;
        applyInject(Inject::None, hold, trigger, release);
        assert(hold == 0 && trigger == 0 && release == 0);
        hold = kButtonX | 0x1; trigger = kButtonX; release = kButtonX;
        hideButton(kButtonX, hold, trigger, release);
        assert(hold == 0x1 && trigger == 0 && release == 0);
    }

    // One scratch buffer is reused across frames while it is big enough and aligned enough.
    assert(canReuseScratch(8192, 256, 8192, 256));   // same size
    assert(canReuseScratch(8192, 256, 2048, 256));   // smaller request fits
    assert(canReuseScratch(8192, 512, 2048, 256));   // stricter alignment satisfies a weaker one
    assert(!canReuseScratch(2048, 256, 8192, 256));  // too small: grow
    assert(!canReuseScratch(8192, 256, 2048, 512));  // alignment too weak: reallocate
    assert(!canReuseScratch(0, 0, 2048, 256));       // nothing allocated yet
    return 0;
}
