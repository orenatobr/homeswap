// HomeSwap: shows the Wii U Menu (Home) on the TV and the Mii plaza on the GamePad.
// The swap only runs inside the Wii U Menu; games and other apps are untouched.
// The screen swap and the anti-aliasing workaround follow SwipSwapMe by Maschell (GPLv3);
// the "only for one title" filter follows Better Settings by Fangal (GPLv3).
#include <coreinit/cache.h>
#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <gx2/enum.h>
#include <gx2/event.h>
#include <gx2/mem.h>
#include <gx2/surface.h>
#include <memory/mappedmemory.h>
#include <padscore/kpad.h>
#include <sysapp/title.h>
#include <vpad/input.h>
#include <wups.h>
#include <wups/config/WUPSConfigItemBoolean.h>
#include <wups/config_api.h>

#include "logic.h"

static_assert(GX2_SCAN_TARGET_TV == kScanTV && GX2_SCAN_TARGET_DRC == kScanDRC, "scan target values changed");
static_assert(VPAD_BUTTON_X == kButtonX, "X button value changed");
static_assert(WPAD_PRO_BUTTON_X == kKpadButtonX && WPAD_CLASSIC_BUTTON_X == kKpadButtonX, "KPAD X button value changed");

WUPS_PLUGIN_NAME("HomeSwap");
WUPS_PLUGIN_DESCRIPTION("Home on the TV, Mii plaza on the GamePad (Wii U Menu only)");
WUPS_PLUGIN_VERSION("v0.5.1");
WUPS_PLUGIN_AUTHOR("orenatobr");
WUPS_PLUGIN_LICENSE("GPLv3");

WUPS_USE_STORAGE("HomeSwap");

static bool sEnabled    = true;
static bool sConfigOpen = false; // keep the Aroma config menu on its usual screens
static bool sInHome     = false;
// Where the Home is: picked by the controller in use, flipped by X. Saved on every change (the
// "seen_home_at" and "seen_pad" keys of HomeSwap.json) and read back when the console boots, so the
// Home stays where it was across a shutdown or an app, and nothing is changed at start.
static HomeState sHome;
static bool sFirstStart = true; // the menu's first start after boot
// Brings the menu to the layout sHome needs. The render thread reads the screens and the input
// thread sends the press; unlocked, so at worst a reading is one sample late.
static LayoutSync sSync;
static uint64_t sMenuTitleId = 0;

static void enabledChanged(ConfigItemBoolean *, bool value)
{
    sEnabled = value;
    WUPSStorageAPI::Store("enabled", value);
}

static void nativeChanged(ConfigItemBoolean *, bool value)
{
    sHome.nativeOnOther = value;
    WUPSStorageAPI::Store("native_on_other", value);
}

static WUPSConfigAPICallbackStatus configOpened(WUPSConfigCategoryHandle rootHandle)
{
    sConfigOpen = true;
    WUPSConfigCategory root(rootHandle);
    try {
        root.add(WUPSConfigItemBoolean::Create("enabled", "Home on the TV (Wii U Menu only)", true, sEnabled, enabledChanged));
        root.add(WUPSConfigItemBoolean::Create("native_on_other", "Pro/Wii Remote: the menu's own TV Home", true, sHome.nativeOnOther, nativeChanged));
    } catch (...) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

static void configClosed()
{
    WUPSStorageAPI::SaveStorage();
    sConfigOpen = false;
    // The setting may need the menu in the other layout: have it drawn (nothing happens before a controller is seen).
    syncStart(sSync, sInHome && sEnabled ? wantedLayout(sHome) : Layout::Unknown);
}

INITIALIZE_PLUGIN()
{
    sMenuTitleId = _SYSGetSystemApplicationTitleId(SYSTEM_APP_ID_WII_U_MENU);

    WUPSConfigAPIOptionsV1 opts = {.name = "HomeSwap"};
    if (WUPSConfigAPI_Init(opts, configOpened, configClosed) != WUPSCONFIG_API_RESULT_SUCCESS) {
        OSReport("HomeSwap: failed to init config api\n");
    }
    WUPSStorageAPI::GetOrStoreDefault("enabled", sEnabled, true);
    WUPSStorageAPI::GetOrStoreDefault("native_on_other", sHome.nativeOnOther, true);
    int32_t at = 0, pad = 0; // an unreadable value means no place yet
    WUPSStorageAPI::GetOrStoreDefault("seen_home_at", at, 0);
    WUPSStorageAPI::GetOrStoreDefault("seen_pad", pad, 0);
    if (at >= 0 && at <= (int32_t) HomeAt::OnGamePad && pad >= 0 && pad <= (int32_t) Pad::Other) {
        sHome.at  = (HomeAt) at;
        sHome.pad = (Pad) pad;
    }
    WUPSStorageAPI::SaveStorage();
}

ON_APPLICATION_START()
{
    sInHome = OSGetTitleID() == sMenuTitleId;
    // Nothing is changed at boot: the menu keeps its own swap, and the plugin its place from the file.
    // At boot the plugin only reads what the menu draws, so the first X can press at once. Coming
    // back from an app the placed Home is checked, in case the menu forgot its swap.
    sSync.known = Layout::Unknown; // an app may have left the menu in either layout
    syncStart(sSync, sInHome && sEnabled ? wantedLayout(sHome) : Layout::Unknown, sFirstStart);
    sFirstStart = false;
}

// What the plugin sees from the controllers, saved to its config file (HomeSwap.json) when the first
// sample arrives and on every X press, so a misbehaving console can be checked over FTP.
static int32_t sSeenCalls = 0;
static int32_t sSeenTriggers = 0;
static int32_t sSeenPadTriggers = 0; // X on a Pro or Classic Controller

// How long the last move of the Home to the menu's own swap took, in ms, for the same file: from X
// to the press going out (about 0 with a known layout), and from the press until a reading shows the
// wanted layout (reading every 250 ms).
static uint64_t sFlipAt   = 0;
static uint64_t sPressAt  = 0;
static uint64_t sLandedAt = 0;

static void saveSeen()
{
    WUPSStorageAPI::Store("seen_calls", sSeenCalls);
    WUPSStorageAPI::Store("seen_x_triggers", sSeenTriggers);
    WUPSStorageAPI::Store("seen_pad_x_triggers", sSeenPadTriggers);
    WUPSStorageAPI::Store("seen_home_at", (int32_t) sHome.at);
    WUPSStorageAPI::Store("seen_pad", (int32_t) sHome.pad);
    WUPSStorageAPI::Store("seen_fix_presses", (int32_t) sSync.presses);
    WUPSStorageAPI::SaveStorage();
}

static uint64_t nowMs()
{
    return (uint64_t) OSTicksToMilliseconds(OSGetSystemTime());
}

static bool ours()
{
    return isOurs(sEnabled, sConfigOpen, sInHome);
}

// The Home moved: have the menu draw the layout that goes with the new place.
static void retarget()
{
    sFlipAt   = nowMs();
    sPressAt  = 0;
    sLandedAt = 0;
    syncStart(sSync, wantedLayout(sHome));
}

// One controller sample: note which controller is in use, then let X flip the Home. Returns true
// when the state changed, so the caller can save what it saw.
static bool feedSample(Pad pad, bool active, uint32_t &hold, uint32_t &trigger, uint32_t &release, uint32_t xButton)
{
    if (!ours()) {
        return false;
    }
    const uint64_t now = nowMs();
    bool moved         = active && padSeen(sHome, pad, now);
    moved |= trackX(sHome, now, true, hold, trigger, release, xButton);
    if (moved) {
        retarget();
    }
    return moved;
}

// A stick pushed well off centre counts as use; resting ones drift a little.
static bool stickUsed(float x, float y)
{
    return x > 0.5f || x < -0.5f || y > 0.5f || y < -0.5f;
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *outError)
{
    VPADReadError error = VPAD_READ_NO_SAMPLES;
    const int32_t result = real_VPADRead(chan, buffers, count, &error);
    if (outError != nullptr) {
        *outError = error;
    }

    if (chan == VPAD_CHAN_0 && error == VPAD_READ_SUCCESS && result > 0) {
        bool changed = false;
        if (sInHome && sSeenCalls++ == 0) {
            changed = true;
        }
        for (int32_t i = 0; i < result; i++) {
            if (sInHome && (buffers[i].trigger & kButtonX)) {
                sSeenTriggers++;
                changed = true;
            }
            const bool used = buffers[i].hold != 0 || buffers[i].tpNormal.touched != 0;
            if (feedSample(Pad::GamePad, used, buffers[i].hold, buffers[i].trigger, buffers[i].release, kButtonX)) {
                changed = true;
            }
        }
        if (ours()) {
            const Inject inject = syncStep(sSync, nowMs());
            for (int32_t i = 0; i < result; i++) {
                applyInject(inject, buffers[i].hold, buffers[i].trigger, buffers[i].release);
            }
            if (inject == Inject::Press) {
                sPressAt = nowMs();
                WUPSStorageAPI::Store("seen_flip_to_press_ms", (int32_t) (sPressAt - sFlipAt));
                changed = true;
            }
            if (sPressAt != 0 && sLandedAt != 0) {
                WUPSStorageAPI::Store("seen_press_to_layout_ms", (int32_t) (sLandedAt - sPressAt));
                sPressAt = 0;
                changed  = true;
            }
        }
        if (changed) {
            saveSeen();
        }
    }
    return result;
}

// The Pro and Classic Controllers (X) and the Wii Remote (no X) are the "other" controllers.
// KPADRead ends up here too.
DECL_FUNCTION(uint32_t, KPADReadEx, KPADChan chan, KPADStatus *data, uint32_t size, KPADError *outError)
{
    const uint32_t result = real_KPADReadEx(chan, data, size, outError);
    bool changed          = false;
    for (uint32_t i = 0; data != nullptr && i < result && i < size; i++) {
        const uint8_t ext   = data[i].extensionType;
        const bool pro      = ext == WPAD_EXT_PRO_CONTROLLER;
        const bool classic  = ext == WPAD_EXT_CLASSIC || ext == WPAD_EXT_MPLUS_CLASSIC;
        if (!pro && !classic) {
            // A Wii Remote has no X: it only tells that it is the controller in use.
            uint32_t none = 0;
            changed |= feedSample(Pad::Other, data[i].hold != 0, none, none, none, 0);
            continue;
        }
        const KPADVec2D &left  = pro ? data[i].pro.leftStick : data[i].classic.leftStick;
        const KPADVec2D &right = pro ? data[i].pro.rightStick : data[i].classic.rightStick;
        uint32_t &hold         = pro ? data[i].pro.hold : data[i].classic.hold;
        uint32_t &trigger      = pro ? data[i].pro.trigger : data[i].classic.trigger;
        uint32_t &release      = pro ? data[i].pro.release : data[i].classic.release;
        if (sInHome && (trigger & kKpadButtonX)) {
            sSeenPadTriggers++;
            changed = true;
        }
        const bool used = hold != 0 || stickUsed(left.x, left.y) || stickUsed(right.x, right.y);
        changed |= feedSample(Pad::Other, used, hold, trigger, release, kKpadButtonX);
    }
    if (changed) {
        saveSeen();
    }
    return result;
}

// Scratch surface for the AA resolve, kept between frames: allocating and freeing a few MB
// of mapped memory on every frame fragments the heap and shows up as occasional stutter.
// Only the GX2 render thread touches it. The GPU runs commands in order, so overwriting it
// on the next frame cannot race with the previous copy.
static void *sScratch          = nullptr;
static uint32_t sScratchSize   = 0;
static uint32_t sScratchAlign  = 0;

static void freeScratch()
{
    if (sScratch != nullptr) {
        MEMFreeToMappedMemory(sScratch);
        sScratch      = nullptr;
        sScratchSize  = 0;
        sScratchAlign = 0;
    }
}

static void *scratchFor(uint32_t size, uint32_t align)
{
    if (!canReuseScratch(sScratchSize, sScratchAlign, size, align)) {
        freeScratch();
        sScratch = MEMAllocFromMappedMemoryForGX2Ex(size, align);
        if (sScratch != nullptr) {
            sScratchSize  = size;
            sScratchAlign = align;
        }
    }
    return sScratch;
}

// A linear copy of a menu buffer that the CPU can read. It lives only while the start check runs.
static void *sRead            = nullptr;
static uint32_t sReadSize     = 0;
static uint64_t sLastSample   = 0;
static bool sSampling         = false;
static bool sGridSeen[2]      = {};
static uint32_t sSampled      = 0; // bit 0: TV, bit 1: GamePad

static void freeReadback()
{
    if (sRead != nullptr) {
        MEMFreeToMappedMemory(sRead);
        sRead     = nullptr;
        sReadSize = 0;
    }
}

// Whether what the menu drew into this buffer is the Home grid.
static bool showsHomeGrid(GX2ColorBuffer *colorBuffer)
{
    GX2Surface source = colorBuffer->surface;
    if (source.aa != GX2_AA_MODE1X) {
        source.aa = GX2_AA_MODE1X;
        GX2CalcSurfaceSizeAndAlignment(&source);
        source.image = scratchFor(source.imageSize, source.alignment);
        if (source.image == nullptr) {
            return false;
        }
        GX2ResolveAAColorBuffer(colorBuffer, &source, 0, 0);
    }

    GX2Surface linear = source;
    linear.tileMode   = GX2_TILE_MODE_LINEAR_ALIGNED;
    linear.swizzle    = 0;
    linear.mipLevels  = 1;
    linear.mipmaps    = nullptr;
    GX2CalcSurfaceSizeAndAlignment(&linear);
    if (linear.imageSize > sReadSize) {
        freeReadback();
        sRead = MEMAllocFromMappedMemoryForGX2Ex(linear.imageSize, linear.alignment);
        if (sRead == nullptr) {
            return false;
        }
        sReadSize = linear.imageSize;
    }
    linear.image = sRead;
    DCFlushRange(sRead, linear.imageSize);
    GX2CopySurface(&source, 0, 0, &linear, 0, 0);
    GX2DrawDone();
    DCInvalidateRange(sRead, linear.imageSize);

    const uint32_t *pixels = (const uint32_t *) sRead;
    const uint32_t *row    = pixels + (kGridY * linear.height / 90) * linear.pitch;
    return isHomeGrid(row[kGridOrangeX * linear.width / 160], row[kGridBlueX * linear.width / 160]);
}

ON_APPLICATION_ENDS()
{
    freeReadback();
    freeScratch();
}

// Reads both screens of one frame, a few times a second, while the start check runs.
static void watchLayout(GX2ColorBuffer *colorBuffer, GX2ScanTarget scanTarget)
{
    if (!sSync.active || !sInHome || sConfigOpen) {
        if (!sSync.active) {
            freeReadback();
        }
        sSampling = false;
        return;
    }
    if (scanTarget != GX2_SCAN_TARGET_TV && scanTarget != GX2_SCAN_TARGET_DRC) {
        return;
    }
    const uint64_t now = nowMs();
    if (!sSampling && now - sLastSample >= kSampleMs) {
        sSampling   = true;
        sSampled    = 0;
        sLastSample = now;
    }
    if (!sSampling) {
        return;
    }
    const int screen  = scanTarget == GX2_SCAN_TARGET_DRC;
    sGridSeen[screen] = showsHomeGrid(colorBuffer);
    sSampled |= 1u << screen;
    if (sSampled == 3) {
        sSampling             = false;
        const Layout layout   = layoutOf(sGridSeen[0], sGridSeen[1]);
        if (sPressAt != 0 && sLandedAt == 0 && layout == sSync.want) {
            sLandedAt = now;
        }
        syncSaw(sSync, layout, now);
    }
}

DECL_FUNCTION(void, GX2CopyColorBufferToScanBuffer, GX2ColorBuffer *colorBuffer, GX2ScanTarget scan_target)
{
    watchLayout(colorBuffer, scan_target); // before the swap: what the menu drew for each screen
    const bool swap = shouldSwap(ours(), sHome) && !syncHoldsSwap(sSync);
    scan_target     = (GX2ScanTarget) swappedTarget(swap, (uint32_t) scan_target);

    if (swap && colorBuffer->surface.aa != GX2_AA_MODE1X) {
        // An anti-aliased buffer has to be resolved before it can go to the other screen.
        GX2Surface tempSurface = colorBuffer->surface;
        tempSurface.aa         = GX2_AA_MODE1X;
        GX2CalcSurfaceSizeAndAlignment(&tempSurface);

        tempSurface.image = scratchFor(tempSurface.imageSize, tempSurface.alignment);
        if (tempSurface.image != nullptr) {
            GX2ResolveAAColorBuffer(colorBuffer, &tempSurface, 0, 0);

            GX2Surface surfaceCpy = colorBuffer->surface;
            colorBuffer->surface  = tempSurface;
            real_GX2CopyColorBufferToScanBuffer(colorBuffer, scan_target);
            colorBuffer->surface = surfaceCpy;
            return;
        }
        OSReport("HomeSwap: failed to allocate %d bytes to resolve AA\n", tempSurface.imageSize);
    }

    real_GX2CopyColorBufferToScanBuffer(colorBuffer, scan_target);
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
WUPS_MUST_REPLACE(KPADReadEx, WUPS_LOADER_LIBRARY_PADSCORE, KPADReadEx);
WUPS_MUST_REPLACE(GX2CopyColorBufferToScanBuffer, WUPS_LOADER_LIBRARY_GX2, GX2CopyColorBufferToScanBuffer);
