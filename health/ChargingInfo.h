/*
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace kj7 {

struct ChargerReadings {
    int32_t online = -1;
    std::string usbType;
    std::string vendorType;
    int32_t maxVoltageUv = 0;
    int32_t maxCurrentUa = 0;
    int32_t inputLimitUa = 0;
    int32_t vbusMv = 0;
};

struct ChargingInfo {
    bool acOnline;
    bool usbOnline;
    bool otherOnline;
    int32_t maxVoltageUv;
    int32_t maxCurrentUa;
};

inline std::string_view ActiveUsbType(const std::string& types) {
    const auto begin = types.find('[');
    if (begin == std::string::npos) return {};
    const auto end = types.find(']', begin + 1);
    if (end == std::string::npos) return {};
    return std::string_view(types).substr(begin + 1, end - begin - 1);
}

inline void UpdateChargingInfo(const ChargerReadings& readings, ChargingInfo* info) {
    if (readings.online == 0) {
        info->acOnline = false;
        info->usbOnline = false;
    }
    const bool wired = readings.online == 1 || info->acOnline || info->usbOnline;
    if (!wired) {
        if (!info->otherOnline) {
            info->maxVoltageUv = 0;
            info->maxCurrentUa = 0;
        }
        return;
    }

    auto type = ActiveUsbType(readings.usbType);
    if (type.empty() || type == "Unknown") type = readings.vendorType;
    if (type == "DCP" || type == "NONSTAND" || type == "PD" || type == "PD_DRP" || type == "RFC" ||
        type == "PE" || type == "PE2" || type == "PE4" || type == "PD_PPS" || type == "HVDCP" ||
        type == "TC30") {
        info->acOnline = true;
        info->usbOnline = false;
    } else if (type == "SDP" || type == "CDP" || type == "C") {
        info->acOnline = false;
        info->usbOnline = true;
    }

    const bool validVbus =
        readings.vbusMv > 0 && readings.vbusMv <= std::numeric_limits<int32_t>::max() / 1000;
    // Charging_mode calls PE5 readiness, which disables the SC8548 ADC.
    // tran-auto-test/chg_type uses the passive is_algo_running callback instead.
    const bool chargePump = (readings.vendorType == "RFC" || readings.vendorType == "PD_PPS") &&
                            validVbus && readings.vbusMv >= 6500 && info->acOnline;

    // KJ7 reports zero charger maxima. Never substitute net battery current.
    info->maxCurrentUa = readings.maxCurrentUa > 0 ? readings.maxCurrentUa : 0;
    // The switching charger's input limit does not describe the PE5 charge pump.
    if (!chargePump && readings.inputLimitUa > 0 &&
        (info->maxCurrentUa == 0 || readings.inputLimitUa < info->maxCurrentUa)) {
        info->maxCurrentUa = readings.inputLimitUa;
    }
    info->maxVoltageUv = readings.maxVoltageUv > 0 ? readings.maxVoltageUv : 0;
    if (info->maxVoltageUv == 0 && validVbus) {
        info->maxVoltageUv = readings.vbusMv * 1000;
    }
}

}  // namespace kj7
