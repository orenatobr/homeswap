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
WUPS_PLUGIN_VERSION("v0.4.6");
WUPS_PLUGIN_AUTHOR("orenatobr");
WUPS_PLUGIN_LICENSE("GPLv3");

WUPS_USE_STORAGE("HomeSwap");

static bool sEnabled    = true;
static bool sConfigOpen = false; // keep the Aroma config menu on its usual screens
static bool sInHome     = false;
static XTracker sX; // X in the Home cycles the three screen layouts; not saved, so every boot starts in A
// At menu start: is the menu swapped, and if so put it back. The render thread reads the screens
// and the input thread sends the press; unlocked, so at worst a reading is one sample late.
static LayoutSync sSync;
static uint64_t sMenuTitleId = 0;

static void enabledChanged(ConfigItemBoolean *, bool value)
{
    sEnabled = value;
    WUPSStorageAPI::Store("enabled", value);
}

static WUPSConfigAPICallbackStatus configOpened(WUPSConfigCategoryHandle rootHandle)
{
    sConfigOpen = true;
    WUPSConfigCategory root(rootHandle);
    try {
        root.add(WUPSConfigItemBoolean::Create("enabled", "Home on the TV (Wii U Menu only)", true, sEnabled, enabledChanged));
    } catch (...) {
        return WUPSCONFIG_API_CALLBACK_RESULT_ERROR;
    }
    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

static void configClosed()
{
    WUPSStorageAPI::SaveStorage();
    sConfigOpen = false;
}

INITIALIZE_PLUGIN()
{
    sMenuTitleId = _SYSGetSystemApplicationTitleId(SYSTEM_APP_ID_WII_U_MENU);

    WUPSConfigAPIOptionsV1 opts = {.name = "HomeSwap"};
    if (WUPSConfigAPI_Init(opts, configOpened, configClosed) != WUPSCONFIG_API_RESULT_SUCCESS) {
        OSReport("HomeSwap: failed to init config api\n");
    }
    WUPSStorageAPI::GetOrStoreDefault("enabled", sEnabled, true);
    WUPSStorageAPI::SaveStorage();
}

ON_APPLICATION_START()
{
    sInHome = OSGetTitleID() == sMenuTitleId;
    sX       = XTracker{}; // the cycle restarts in A
    sSync    = LayoutSync{sInHome && sEnabled};
}

// What the plugin sees from the controllers, saved to its config file (HomeSwap.json) when the first
// sample arrives and on every X press, so a misbehaving console can be checked over FTP.
static int32_t sSeenCalls = 0;
static int32_t sSeenTriggers = 0;
static int32_t sSeenPadTriggers = 0; // X on a Pro or Classic Controller

static void saveSeen()
{
    WUPSStorageAPI::Store("seen_calls", sSeenCalls);
    WUPSStorageAPI::Store("seen_x_triggers", sSeenTriggers);
    WUPSStorageAPI::Store("seen_pad_x_triggers", sSeenPadTriggers);
    WUPSStorageAPI::Store("seen_x_state", (int32_t) sX.state);
    WUPSStorageAPI::Store("seen_fix_presses", (int32_t) sSync.presses);
    WUPSStorageAPI::SaveStorage();
}

static uint64_t nowMs()
{
    return (uint64_t) OSTicksToMilliseconds(OSGetSystemTime());
}

// One controller sample: the cycle takes the press, unless the start check is using X right now.
static void feedX(uint32_t &hold, uint32_t &trigger, uint32_t &release, uint32_t xButton)
{
    if (sInHome && syncOwnsX(sSync)) {
        hideButton(xButton, hold, trigger, release);
        return;
    }
    trackX(sX, nowMs(), sInHome, sConfigOpen, hold, trigger, release, xButton);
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
            feedX(buffers[i].hold, buffers[i].trigger, buffers[i].release, kButtonX);
        }
        if (sInHome && !sConfigOpen) {
            const Inject inject = syncStep(sSync, nowMs());
            for (int32_t i = 0; i < result; i++) {
                applyInject(inject, buffers[i].hold, buffers[i].trigger, buffers[i].release);
            }
            if (inject == Inject::Press) {
                changed = true;
            }
        }
        if (changed) {
            saveSeen();
        }
    }
    return result;
}

// The menu also swaps on the X of a Pro or Classic Controller, so those go through the same cycle.
// KPADRead ends up here too.
DECL_FUNCTION(uint32_t, KPADReadEx, KPADChan chan, KPADStatus *data, uint32_t size, KPADError *outError)
{
    const uint32_t result = real_KPADReadEx(chan, data, size, outError);
    bool changed          = false;
    for (uint32_t i = 0; data != nullptr && i < result && i < size; i++) {
        const uint8_t ext = data[i].extensionType;
        const bool pro    = ext == WPAD_EXT_PRO_CONTROLLER;
        if (!pro && ext != WPAD_EXT_CLASSIC && ext != WPAD_EXT_MPLUS_CLASSIC) {
            continue; // a Wii Remote has no X
        }
        uint32_t &hold    = pro ? data[i].pro.hold : data[i].classic.hold;
        uint32_t &trigger = pro ? data[i].pro.trigger : data[i].classic.trigger;
        uint32_t &release = pro ? data[i].pro.release : data[i].classic.release;
        if (sInHome && (trigger & kKpadButtonX)) {
            sSeenPadTriggers++;
            changed = true;
        }
        feedX(hold, trigger, release, kKpadButtonX);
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
        sSampling = false;
        syncSaw(sSync, layoutOf(sGridSeen[0], sGridSeen[1]), now);
    }
}

DECL_FUNCTION(void, GX2CopyColorBufferToScanBuffer, GX2ColorBuffer *colorBuffer, GX2ScanTarget scan_target)
{
    watchLayout(colorBuffer, scan_target); // before the swap: what the menu drew for each screen
    const bool swap = shouldSwap(sEnabled, sConfigOpen, sInHome, sX.state) && !syncHoldsSwap(sSync);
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
