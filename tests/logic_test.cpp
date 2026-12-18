#include "../source/logic.h"
#include <cassert>
#include <initializer_list>

int main()
{
    const HomeState padOnTv{Pad::GamePad, HomeAt::OnTv};
    const HomeState otherOnTv{Pad::Other, HomeAt::OnTv};
    const HomeState padOnPad{Pad::GamePad, HomeAt::OnGamePad};
    const HomeState otherOnPad{Pad::Other, HomeAt::OnGamePad};

    // The plugin only owns the controllers in the Home, enabled, with the config menu closed.
    assert(isOurs(true, false, true));
    assert(!isOurs(false, false, true));  // plugin disabled
    assert(!isOurs(true, true, true));    // Aroma config menu open
    assert(!isOurs(true, false, false));  // game or other app

    // The plugin swaps the scan targets only for the Home on the TV with the GamePad in use. With
    // another controller the menu's own swap does it, and on the GamePad nothing swaps.
    assert(shouldSwap(true, padOnTv));
    assert(!shouldSwap(true, otherOnTv));
    assert(!shouldSwap(true, padOnPad));
    assert(!shouldSwap(true, otherOnPad));
    assert(!shouldSwap(false, padOnTv));
    assert(!shouldSwap(true, HomeState{}));                   // nothing seen yet

    // The layout the menu has to draw for each state; no controller seen yet: leave it alone.
    assert(wantedLayout(padOnTv) == Layout::Normal);          // the plugin swaps, the menu is normal
    assert(wantedLayout(otherOnTv) == Layout::Swapped);       // the menu swaps
    assert(wantedLayout(padOnPad) == Layout::Normal);
    assert(wantedLayout(otherOnPad) == Layout::Normal);
    assert(wantedLayout(HomeState{}) == Layout::Unknown);

    // Setting "native on other" off: the Pro, Classic and Wii Remote use the plugin's swap like the
    // GamePad, so the menu stays normal and no X is ever pressed for it.
    {
        HomeState h{Pad::Other, HomeAt::OnTv};
        h.nativeOnOther = false;
        assert(shouldSwap(true, h));
        assert(wantedLayout(h) == Layout::Normal);
        h.at = HomeAt::OnGamePad;
        assert(!shouldSwap(true, h) && wantedLayout(h) == Layout::Normal);
        HomeState on{Pad::Other, HomeAt::OnTv};          // the default keeps the menu's own swap
        assert(on.nativeOnOther && !shouldSwap(true, on) && wantedLayout(on) == Layout::Swapped);
    }

    assert(swappedTarget(true, kScanTV) == kScanDRC);
    assert(swappedTarget(true, kScanDRC) == kScanTV);
    assert(swappedTarget(false, kScanTV) == kScanTV);
    assert(swappedTarget(false, kScanDRC) == kScanDRC);
    assert(swappedTarget(true, kScanTV | kScanDRC) == (kScanTV | kScanDRC)); // combined targets untouched

    // The first controller seen puts the Home on the TV, and nothing happens before that.
    {
        HomeState h;
        assert(!padSeen(h, Pad::None, 0) && h.at == HomeAt::Untouched);
        assert(padSeen(h, Pad::GamePad, 100));
        assert(h.pad == Pad::GamePad && h.at == HomeAt::OnTv);
        assert(!padSeen(h, Pad::GamePad, 200));                // same controller: no change
    }

    // A change of controller sends the Home to the TV for the new one, even from the GamePad side,
    // but not twice within the pause, so two devices in use together do not flip the screens.
    {
        HomeState h{Pad::GamePad, HomeAt::OnGamePad, 1000};
        assert(!padSeen(h, Pad::Other, 1000 + kPadSwitchMs - 1));
        assert(h.pad == Pad::GamePad && h.at == HomeAt::OnGamePad);
        assert(padSeen(h, Pad::Other, 1000 + kPadSwitchMs));
        assert(h.pad == Pad::Other && h.at == HomeAt::OnTv && h.changed == 1000 + kPadSwitchMs);
        assert(padSeen(h, Pad::GamePad, 1000 + 2 * kPadSwitchMs));
        assert(h.pad == Pad::GamePad && h.at == HomeAt::OnTv);
    }

    // X flips the Home between the TV and the GamePad, and is hidden from the menu every time, hold
    // and release included. One press reaches the plugin several times (every reader of the GamePad
    // gets the same trigger): the copies arrive within a few milliseconds and flip it once.
    {
        HomeState h{Pad::GamePad, HomeAt::OnTv};
        for (int copy = 0; copy < 3; copy++) {
            uint32_t hold = kButtonX | 0x1, trigger = kButtonX, release = 0;
            assert(trackX(h, 1000 + copy, true, hold, trigger, release, kButtonX) == (copy == 0));
            assert(!(hold & kButtonX) && !(trigger & kButtonX)); // hidden from the menu
            assert(hold & 0x1);                                  // other buttons pass
        }
        assert(h.at == HomeAt::OnGamePad);
        uint32_t hold = kButtonX, trigger = 0, release = 0;      // still held
        assert(!trackX(h, 1100, true, hold, trigger, release, kButtonX) && hold == 0);
        hold = 0; trigger = 0; release = kButtonX;               // let go
        assert(!trackX(h, 1200, true, hold, trigger, release, kButtonX) && release == 0);
        assert(h.at == HomeAt::OnGamePad);

        trigger = kButtonX;                                      // a new press, well apart
        assert(trackX(h, 5000, true, hold, trigger, release, kButtonX));
        assert(h.at == HomeAt::OnTv && trigger == 0);
    }

    // A second press inside the debounce window is the same press.
    {
        HomeState h{Pad::GamePad, HomeAt::OnTv};
        uint32_t hold = kButtonX, trigger = kButtonX, release = 0;
        trackX(h, 1000, true, hold, trigger, release, kButtonX);
        hold = kButtonX; trigger = kButtonX; release = 0;
        assert(!trackX(h, 1000 + kPressDebounceMs - 1, true, hold, trigger, release, kButtonX));
        assert(h.at == HomeAt::OnGamePad);
        hold = kButtonX; trigger = kButtonX; release = 0;
        assert(trackX(h, 1000 + kPressDebounceMs, true, hold, trigger, release, kButtonX));
        assert(h.at == HomeAt::OnTv);
    }

    // Other buttons and the idle frame change nothing.
    {
        HomeState h{Pad::GamePad, HomeAt::OnTv};
        uint32_t hold = 0x1, trigger = 0x1, release = 0;
        assert(!trackX(h, 0, true, hold, trigger, release, kButtonX));
        assert(h.at == HomeAt::OnTv && hold == 0x1 && trigger == 0x1);
        hold = 0; trigger = 0;
        assert(!trackX(h, 0, true, hold, trigger, release, kButtonX) && h.at == HomeAt::OnTv);
    }

    // Outside the Home, with the plugin off or with the config menu open, X is untouched.
    {
        HomeState h{Pad::GamePad, HomeAt::OnTv};
        uint32_t hold = kButtonX, trigger = kButtonX, release = 0;
        assert(!trackX(h, 0, false, hold, trigger, release, kButtonX));
        assert(h.at == HomeAt::OnTv && hold == kButtonX && trigger == kButtonX);
    }

    // A Pro or Classic Controller reports X in its own bit and flips the Home the same way; the
    // GamePad's bit means nothing there.
    {
        HomeState h{Pad::Other, HomeAt::OnTv};
        uint32_t hold = kKpadButtonX, trigger = kKpadButtonX, release = 0;
        assert(trackX(h, 1000, true, hold, trigger, release, kKpadButtonX));
        assert(h.at == HomeAt::OnGamePad && trigger == 0 && hold == 0);
        hold = kButtonX; trigger = kButtonX; release = 0;
        assert(!trackX(h, 9000, true, hold, trigger, release, kKpadButtonX));
        assert(h.at == HomeAt::OnGamePad && trigger == kButtonX);
    }

    // With no X (a Wii Remote) the X bit 0 changes nothing and nothing is hidden.
    {
        HomeState h{Pad::Other, HomeAt::OnTv};
        uint32_t hold = 0xFFFF, trigger = 0xFFFF, release = 0xFFFF;
        assert(!trackX(h, 0, true, hold, trigger, release, 0));
        assert(hold == 0xFFFF && trigger == 0xFFFF && release == 0xFFFF && h.at == HomeAt::OnTv);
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

    // Nothing runs until a target is set.
    {
        LayoutSync idle;
        syncSaw(idle, Layout::Swapped, 0);
        assert(syncStep(idle, 0) == Inject::None && !idle.active && !syncHoldsSwap(idle));
        syncStart(idle, Layout::Unknown);                // no controller seen yet: nothing to do
        assert(!idle.active);
    }

    // The menu already draws what is wanted: two readings in a row end it, and no X is ever sent.
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
        syncSaw(s, Layout::Unknown, 0);
        syncSaw(s, Layout::Normal, 250);
        assert(s.active);
        syncSaw(s, Layout::Normal, 500);
        assert(!s.active && syncStep(s, 600) == Inject::None);
    }
    {
        LayoutSync s;                                    // the same, for the menu's own swap
        syncStart(s, Layout::Swapped);
        syncSaw(s, Layout::Swapped, 0);
        syncSaw(s, Layout::Swapped, 250);
        assert(!s.active && s.presses == 0);
    }

    // The menu draws the other layout: two readings, one press (press, hold, release), a pause for
    // the menu to animate, then it is read again. Wanted Normal, the menu swapped:
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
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
    // Wanted Swapped, the menu normal: one press the other way round.
    {
        LayoutSync s;
        syncStart(s, Layout::Swapped);
        syncSaw(s, Layout::Normal, 0);
        syncSaw(s, Layout::Normal, 250);
        assert(syncStep(s, 260) == Inject::Press);
        for (uint32_t i = 1; i < kPressHoldReads; i++) {
            assert(syncStep(s, 260 + i) == Inject::Hold);
        }
        assert(syncStep(s, 400) == Inject::Release);
        syncSaw(s, Layout::Swapped, 400 + kPressSettleMs);
        syncSaw(s, Layout::Swapped, 400 + kPressSettleMs + 250);
        assert(!s.active && s.presses == 1);
    }

    // A change of mind retargets the check: the count starts again, a press going out finishes and
    // the pause for the animation still holds, so no press goes into a moving menu.
    {
        LayoutSync s;
        syncStart(s, Layout::Swapped);
        syncSaw(s, Layout::Normal, 0);
        syncSaw(s, Layout::Normal, 250);
        assert(syncStep(s, 260) == Inject::Press);
        syncStart(s, Layout::Normal);                    // the player pressed X again
        assert(s.presses == 0 && s.active);
        for (uint32_t i = 1; i < kPressHoldReads; i++) {
            assert(syncStep(s, 260 + i) == Inject::Hold);
        }
        assert(syncStep(s, 400) == Inject::Release);
        syncSaw(s, Layout::Swapped, 500);                // inside the pause: no new press
        syncSaw(s, Layout::Swapped, 750);
        assert(!s.pressWanted && syncStep(s, 760) == Inject::None);
        syncSaw(s, Layout::Swapped, 400 + kPressSettleMs);
        syncSaw(s, Layout::Swapped, 400 + kPressSettleMs + 250);
        assert(s.pressWanted);                           // it did not take: press again
    }

    // Once a check has confirmed the menu's layout, a later change of mind presses X at once: no
    // two readings first, which is most of what a flip to the menu's own swap used to wait for.
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
        syncSaw(s, Layout::Normal, 0);
        syncSaw(s, Layout::Normal, 250);
        assert(!s.active && s.known == Layout::Normal);
        syncStart(s, Layout::Swapped);                   // X on the Pro: the menu's own swap
        assert(syncStep(s, 300) == Inject::Press);       // no reading needed first
        assert(s.known == Layout::Unknown);              // what the menu draws is moving now
        for (uint32_t i = 1; i < kPressHoldReads; i++) {
            assert(syncStep(s, 300 + i) == Inject::Hold);
        }
        assert(syncStep(s, 450) == Inject::Release);
        syncSaw(s, Layout::Swapped, 450 + kPressSettleMs);
        syncSaw(s, Layout::Swapped, 450 + kPressSettleMs + 250);
        assert(!s.active && s.known == Layout::Swapped && s.presses == 1);
        syncStart(s, Layout::Swapped);                   // already there: nothing to press
        assert(syncStep(s, 5000) == Inject::None);
        syncStart(s, Layout::Normal);                    // and back
        assert(syncStep(s, 5100) == Inject::Press);
    }
    // A layout that was not confirmed (a press just went out, or nothing was read) still waits for
    // two readings before it presses.
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
        assert(s.known == Layout::Unknown && syncStep(s, 0) == Inject::None);
        syncSaw(s, Layout::Swapped, 0);
        assert(syncStep(s, 10) == Inject::None);
        syncSaw(s, Layout::Swapped, 250);
        assert(syncStep(s, 260) == Inject::Press && s.known == Layout::Unknown);
    }
    // A wrong guess is caught by the readings that follow, and pressed again.
    {
        LayoutSync s;
        s.known = Layout::Normal;                        // stale: the menu is really swapped
        syncStart(s, Layout::Swapped);
        assert(syncStep(s, 0) == Inject::Press);         // this one swaps it back to normal
        for (uint32_t i = 1; i < kPressHoldReads; i++) syncStep(s, i);
        assert(syncStep(s, 200) == Inject::Release);
        syncSaw(s, Layout::Normal, 200 + kPressSettleMs);
        syncSaw(s, Layout::Normal, 200 + kPressSettleMs + 250);
        assert(s.pressWanted && s.presses == 1);
    }
    // The layout is confirmed by the first reading that shows the wanted one, not only after the pause
    // for the animation, so a second X soon after the first presses at once too.
    {
        LayoutSync s;
        s.known = Layout::Normal;
        syncStart(s, Layout::Swapped);
        assert(syncStep(s, 0) == Inject::Press && s.known == Layout::Unknown);
        for (uint32_t i = 1; i < kPressHoldReads; i++) syncStep(s, i);
        assert(syncStep(s, 130) == Inject::Release);
        syncSaw(s, Layout::Swapped, 130 + 500);          // landed, inside the pause
        assert(s.known == Layout::Swapped);
        syncStart(s, Layout::Normal);                    // X again, well before the pause ends
        assert(syncStep(s, 900) == Inject::Press);
    }
    // A reading taken while a press is going out says nothing about where the menu ends up.
    {
        LayoutSync s;
        s.known = Layout::Normal;
        syncStart(s, Layout::Swapped);
        assert(syncStep(s, 0) == Inject::Press);
        syncSaw(s, Layout::Swapped, 50);                 // the old layout of a wrong guess, mid press
        assert(s.known == Layout::Unknown);
    }

    // A read-only check (the first menu start after boot) only learns what the menu draws: it never
    // presses, even when it differs from the wanted layout, and what it saw is what is known.
    {
        LayoutSync s;
        syncStart(s, Layout::Swapped, true);
        syncSaw(s, Layout::Normal, 0);
        assert(syncStep(s, 5) == Inject::None);
        syncSaw(s, Layout::Normal, 250);
        assert(!s.active && !s.pressWanted && s.presses == 0 && s.known == Layout::Normal);
        syncStart(s, Layout::Swapped);                   // the player's first X: now it can press at once
        assert(syncStep(s, 300) == Inject::Press);
    }
    {
        LayoutSync s;
        s.known = Layout::Normal;
        syncStart(s, Layout::Swapped, true);             // read-only never takes the shortcut either
        assert(syncStep(s, 0) == Inject::None);
        syncSaw(s, Layout::Swapped, 0);
        syncSaw(s, Layout::Swapped, 250);
        assert(!s.active && s.known == Layout::Swapped && s.presses == 0);
    }

    // Giving up forgets the confirmed layout.
    {
        LayoutSync s;
        s.known = Layout::Normal;
        syncStart(s, Layout::Normal);
        syncSaw(s, Layout::Unknown, 0);
        syncSaw(s, Layout::Unknown, kSyncGiveUpMs);
        assert(!s.active && s.known == Layout::Unknown);
    }

    // A menu that ignores the press gets it again, a few times at most.
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
        uint64_t now = 0;
        for (int i = 0; i < 200 && s.active; i++, now += kSampleMs) {
            syncSaw(s, Layout::Swapped, now);
            while (syncStep(s, now) != Inject::None && s.reads > 0) {
            }
        }
        assert(!s.active && s.presses == kMaxPresses);
    }

    // A screen that is never recognised ends the check.
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
        syncSaw(s, Layout::Unknown, 100);
        syncSaw(s, Layout::Unknown, 100 + kSyncGiveUpMs - 1);
        assert(s.active);
        syncSaw(s, Layout::Unknown, 100 + kSyncGiveUpMs);
        assert(!s.active);
    }

    // A press that never went out (GamePad off) is dropped with the check, not sent later.
    {
        LayoutSync s;
        syncStart(s, Layout::Normal);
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
