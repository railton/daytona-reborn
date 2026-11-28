// HDR10 composition choice. No SDL and no window: the caller reports whether
// HDR10_ST2084 is supported, whether the display is in HDR, and which GPU
// driver answered.
#pragma once

#include "app/i18n_mark.h"

#include <string>

namespace app {

enum class Hdr10Composition {
    Sdr,
    Hdr10St2084,
};

struct Hdr10Choice {
    Hdr10Composition composition = Hdr10Composition::Sdr;
    std::string reason;
};

inline const char *hdr10_composition_name(Hdr10Composition composition) {
    return composition == Hdr10Composition::Hdr10St2084 ? "HDR10_ST2084" : "SDR";
}

// HDR10_ST2084 is kept only when requested, the composition is supported, and
// the window's display is actually in HDR. Support alone is not enough.
inline Hdr10Choice choose_hdr10(bool requested, bool st2084_supported, bool display_hdr,
                                const char *driver) {
    if (!requested) return {Hdr10Composition::Sdr, "not requested"};
    if (!st2084_supported) {
        const char *name = driver && driver[0] ? driver : "unknown";
        return {Hdr10Composition::Sdr,
                std::string("requested but refused by the display or the driver (") + name + ")"};
    }
    if (!display_hdr) return {Hdr10Composition::Sdr, "requested but the display is not in HDR"};
    return {Hdr10Composition::Hdr10St2084, "requested and supported"};
}

// Whether Settings offers HDR, from the same two facts choose_hdr10 reads,
// checked again when the window moves to another display or the system's
// HDR is switched. backend_ok: a backend with the HDR10 output (Direct3D 12,
// Vulkan).
enum class HdrOffer {
    Available,     // the option can be turned on
    Unsupported,   // the driver or the display has no HDR10 output
    DisplayNotHdr, // supported, but the display is in SDR now
};

inline HdrOffer hdr_offer(bool backend_ok, bool st2084_supported, bool display_hdr) {
    if (!backend_ok || !st2084_supported) return HdrOffer::Unsupported;
    return display_hdr ? HdrOffer::Available : HdrOffer::DisplayNotHdr;
}

// The option's line under it when it cannot be turned on (translated); ""
// when it can.
inline const char *hdr_offer_reason(HdrOffer offer) {
    switch (offer) {
    case HdrOffer::Unsupported:
        return TXR("Not available: the graphics driver or the display has no HDR10 output "
                   "(Direct3D 12 or Vulkan needed).");
    case HdrOffer::DisplayNotHdr:
        return TXR("Not available now: the display is not in HDR mode. Turn HDR on in the system's display "
                   "settings, then come back.");
    case HdrOffer::Available: break;
    }
    return "";
}

}
