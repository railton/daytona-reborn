// HDR10 composition choices, including an SDR display that still reports
// HDR10_ST2084 support. No window and no SDL.

#include "app/hdr10_choice.h"

#include <cstdio>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "hdr10 choice: %s\n", message);
        ++failures;
    }
}
}

int main() {
    const app::Hdr10Choice off = app::choose_hdr10(false, true, true, "direct3d12");
    check(off.composition == app::Hdr10Composition::Sdr, "not requested stays SDR");
    check(off.reason == "not requested", "not requested reason");

    const app::Hdr10Choice on = app::choose_hdr10(true, true, true, "direct3d12");
    check(on.composition == app::Hdr10Composition::Hdr10St2084, "HDR display keeps HDR10_ST2084");
    check(on.reason == "requested and supported", "supported reason");

    const app::Hdr10Choice sdr_display = app::choose_hdr10(true, true, false, "direct3d12");
    check(sdr_display.composition == app::Hdr10Composition::Sdr, "SDR display stays SDR");
    check(sdr_display.reason == "requested but the display is not in HDR", "SDR display reason");

    const app::Hdr10Choice refused = app::choose_hdr10(true, false, true, "direct3d12");
    check(refused.composition == app::Hdr10Composition::Sdr, "refused request stays SDR");
    check(refused.reason == "requested but refused by the display or the driver (direct3d12)",
          "refused reason names the driver");

    const app::Hdr10Choice unnamed = app::choose_hdr10(true, false, false, nullptr);
    check(unnamed.composition == app::Hdr10Composition::Sdr, "missing driver still stays SDR");
    check(unnamed.reason == "requested but refused by the display or the driver (unknown)",
          "missing driver reason");

    // Settings' offer: enabled only when it can be used, a reason otherwise
    check(app::hdr_offer(true, true, true) == app::HdrOffer::Available, "offer: supported and HDR on");
    check(app::hdr_offer(true, true, false) == app::HdrOffer::DisplayNotHdr, "offer: display in SDR");
    check(app::hdr_offer(true, false, true) == app::HdrOffer::Unsupported, "offer: refused by the driver");
    check(app::hdr_offer(true, false, false) == app::HdrOffer::Unsupported, "offer: refused, SDR display");
    check(app::hdr_offer(false, true, true) == app::HdrOffer::Unsupported, "offer: backend without HDR10");
    check(std::string(app::hdr_offer_reason(app::HdrOffer::Available)).empty(), "offer: no reason when available");
    check(std::string(app::hdr_offer_reason(app::HdrOffer::DisplayNotHdr)).find("not in HDR mode") !=
              std::string::npos, "offer: SDR display reason says to turn HDR on");
    check(std::string(app::hdr_offer_reason(app::HdrOffer::Unsupported)).find("no HDR10 output") !=
              std::string::npos, "offer: unsupported reason");
    // the offer and the composition agree on every input
    for (int bits = 0; bits < 4; ++bits) {
        const bool supported = bits & 1, display = bits & 2;
        const bool offered = app::hdr_offer(true, supported, display) == app::HdrOffer::Available;
        const bool chosen = app::choose_hdr10(true, supported, display, "vulkan").composition ==
                            app::Hdr10Composition::Hdr10St2084;
        check(offered == chosen, "offer matches the composition chosen");
    }

    if (failures) return 1;
    std::printf("hdr10 choice: %s, %s\n", app::hdr10_composition_name(off.composition), off.reason.c_str());
    std::printf("hdr10 choice: %s, %s\n", app::hdr10_composition_name(on.composition), on.reason.c_str());
    std::printf("hdr10 choice: %s, %s\n", app::hdr10_composition_name(sdr_display.composition),
                sdr_display.reason.c_str());
    std::printf("hdr10 choice: %s, %s\n", app::hdr10_composition_name(refused.composition),
                refused.reason.c_str());
    std::puts("hdr10 choice: not requested, HDR display, SDR display and refused passed");
    return 0;
}
