/*
 * Copyright (C) 2021 The Android Open Source Project
 * Copyright (C) 2022 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/parseint.h>
#include <android-base/strings.h>
#include <android/binder_interface_utils.h>
#include <health-impl/Health.h>
#include <health/utils.h>

#ifndef CHARGER_FORCE_NO_UI
#define CHARGER_FORCE_NO_UI 0
#endif

#if !CHARGER_FORCE_NO_UI
#include <health-impl/ChargerUtils.h>
#endif

using aidl::android::hardware::health::HalHealthLoop;
using aidl::android::hardware::health::Health;
using aidl::android::hardware::health::HealthInfo;

#if !CHARGER_FORCE_NO_UI
using aidl::android::hardware::health::charger::ChargerCallback;
using aidl::android::hardware::health::charger::ChargerModeMain;
#endif

namespace {

constexpr const char* kInstanceName = "default";
constexpr std::string_view kChargerArg{"--charger"};

constexpr const char* kAdapterCapacityPath = "/sys/devices/platform/charger/adapter_capacity";
constexpr const char* kChargingModePath = "/sys/devices/platform/charger/Charging_mode";
constexpr const char* kAdcChargerVoltagePath = "/sys/devices/platform/charger/ADC_Charger_Voltage";
constexpr const char* kTranBatteryCyclePath = "/sys/devices/platform/charger/tran_battery_cycle";

constexpr const char* kPrimaryDvchgPresentPath = "/sys/class/power_supply/primary_dvchg/present";
constexpr const char* kPrimaryDvchgVoltagePath = "/sys/class/power_supply/primary_dvchg/voltage_now";

constexpr const char* kChargerOnlinePath = "/sys/class/power_supply/charger/online";
constexpr const char* kChargerUsbTypePath = "/sys/class/power_supply/charger/usb_type";
constexpr const char* kChargerVoltageMaxPath = "/sys/class/power_supply/charger/voltage_max";
constexpr const char* kChargerCurrentMaxPath = "/sys/class/power_supply/charger/current_max";
constexpr const char* kChargerInputLimitPath =
        "/sys/class/power_supply/charger/input_current_limit";

constexpr const char* kTatChgTypePath = "/sys/class/power_supply/tran-auto-test/chg_type";
constexpr const char* kTatTaPowerPath = "/sys/class/power_supply/tran-auto-test/ta_power";
constexpr const char* kTatVbusPath = "/sys/class/power_supply/tran-auto-test/vbus";
constexpr const char* kTatVtaMeasurePath = "/sys/class/power_supply/tran-auto-test/vta_measure";
constexpr const char* kTatIbusPath = "/sys/class/power_supply/tran-auto-test/ibus";
constexpr const char* kTatItaMeasurePath = "/sys/class/power_supply/tran-auto-test/ita_measure";

constexpr int64_t kPicowattsPerWatt = 1000000000000LL;
constexpr int32_t kDefaultNominal5vMicrovolts = 5000000;
constexpr int32_t kHvBusThresholdMillivolts = 6500;
constexpr int32_t kHvBusThresholdMicrovolts = 6500000;

bool ReadSysfsString(const char* path, std::string* out) {
    std::string raw;
    if (!android::base::ReadFileToString(path, &raw)) {
        return false;
    }
    *out = android::base::Trim(raw);
    return !out->empty();
}

bool ReadSysfsInt(const char* path, int32_t* out) {
    std::string val;
    if (!ReadSysfsString(path, &val)) {
        return false;
    }
    return android::base::ParseInt(val, out);
}

bool HasActiveUsbTag(const std::string& usb_type, const char* tag) {
    return usb_type.find(tag) != std::string::npos;
}

/**
 * KJ7 keeps switching charger psy type as USB even during 33W PE5.0/PD negotiation,
 * while the SC8548 charge pump exposes no online/current_max/voltage_max attributes.
 * Bridge live VBUS/IBUS telemetry (with negotiated adapter wattage fallback) into
 * HealthInfo so Android reports accurate real-time charging voltage, current, and
 * wattage on any ROM without framework modifications.
 */
class Kj7Health final : public Health {
  public:
    Kj7Health(std::string_view instance_name, std::unique_ptr<struct healthd_config>&& config,
              bool is_charger_mode)
        : Health(instance_name, std::move(config)), is_charger_mode_(is_charger_mode) {}

  protected:
    void UpdateHealthInfo(HealthInfo* health_info) override {
        if (is_charger_mode_ || health_info == nullptr) {
            return;
        }

        // mt6358_battery.ko scales CHARGE_FULL_DESIGN as (q_max / 10) * 1000 (500000 uAh).
        if (health_info->batteryFullChargeDesignCapacityUah > 0 &&
            health_info->batteryFullChargeDesignCapacityUah < 1000000 &&
            health_info->batteryFullChargeUah >= 1000000) {
            health_info->batteryFullChargeDesignCapacityUah *= 10;
        }

        int32_t tran_cycle = 0;
        if (ReadSysfsInt(kTranBatteryCyclePath, &tran_cycle) &&
            tran_cycle > health_info->batteryCycleCount) {
            health_info->batteryCycleCount = tran_cycle;
        }

        int32_t chg_online = 0;
        int32_t dvchg_present = 0;
        ReadSysfsInt(kChargerOnlinePath, &chg_online);
        ReadSysfsInt(kPrimaryDvchgPresentPath, &dvchg_present);

        std::string tat_chg_type;
        int32_t tat_ta_power = 0;
        ReadSysfsString(kTatChgTypePath, &tat_chg_type);
        ReadSysfsInt(kTatTaPowerPath, &tat_ta_power);

        const bool wired_online = health_info->chargerAcOnline || health_info->chargerUsbOnline ||
                                  chg_online == 1 || dvchg_present == 1 ||
                                  (!tat_chg_type.empty() && tat_chg_type != "Unknown" &&
                                   tat_ta_power > 0);
        if (!wired_online) {
            return;
        }

        int32_t adapter_watts = 0;
        ReadSysfsInt(kAdapterCapacityPath, &adapter_watts);

        std::string chg_mode;
        ReadSysfsString(kChargingModePath, &chg_mode);

        int32_t vbus_mv = 0;
        if (!ReadSysfsInt(kAdcChargerVoltagePath, &vbus_mv) || vbus_mv <= 0) {
            ReadSysfsInt(kTatVbusPath, &vbus_mv);
        }

        int32_t dvchg_uv = 0;
        ReadSysfsInt(kPrimaryDvchgVoltagePath, &dvchg_uv);

        int32_t vta_mv = 0;
        ReadSysfsInt(kTatVtaMeasurePath, &vta_mv);

        int32_t tat_ibus_ma = 0;
        ReadSysfsInt(kTatIbusPath, &tat_ibus_ma);

        int32_t tat_ita_ma = 0;
        ReadSysfsInt(kTatItaMeasurePath, &tat_ita_ma);

        /*
         * Guard against stale adapter_capacity values on standard 5V DCP adapters:
         * require either an active PE5/RFC/PD>=20W/charge-pump signal or elevated VBUS.
         */
        const bool hv_bus_active =
                (dvchg_present == 1 || vbus_mv >= kHvBusThresholdMillivolts ||
                 dvchg_uv >= kHvBusThresholdMicrovolts || vta_mv >= kHvBusThresholdMillivolts);
        const bool tat_is_rfc = (tat_chg_type == "RFC" || tat_chg_type == "WIRELESS_PE50");
        const bool tat_is_pd_hv = (tat_chg_type == "PD" && tat_ta_power >= 20);
        const bool is_pe5 =
                (chg_mode == "P5" || tat_is_rfc || tat_is_pd_hv || dvchg_present == 1 ||
                 (adapter_watts >= 20 && hv_bus_active));
        const bool is_hv_fast =
                (chg_mode == "PE4" || chg_mode == "PDC" || chg_mode == "PE2" || chg_mode == "PE" ||
                 tat_chg_type == "PE4" ||
                 (tat_chg_type == "PD" && (tat_ta_power >= 15 || hv_bus_active)) ||
                 tat_chg_type == "PE2" || tat_chg_type == "PE" || tat_chg_type == "HVDCP" ||
                 tat_chg_type == "TC30" || tat_ta_power >= 15 ||
                 (adapter_watts > 0 && adapter_watts < 20 && hv_bus_active));

        std::string usb_type;
        ReadSysfsString(kChargerUsbTypePath, &usb_type);

        int32_t chg_vmax_uv = 0;
        int32_t chg_imax_ua = 0;
        int32_t chg_icl_ua = 0;
        ReadSysfsInt(kChargerVoltageMaxPath, &chg_vmax_uv);
        ReadSysfsInt(kChargerCurrentMaxPath, &chg_imax_ua);
        ReadSysfsInt(kChargerInputLimitPath, &chg_icl_ua);

        const bool is_dcp =
                HasActiveUsbTag(usb_type, "[DCP]") || tat_chg_type == "DCP" ||
                tat_chg_type == "NONSTAND";
        const bool is_pd =
                HasActiveUsbTag(usb_type, "[PD]") || HasActiveUsbTag(usb_type, "[PD_DRP]") ||
                tat_chg_type == "PD";
        if (is_pe5 || is_hv_fast || is_dcp || is_pd) {
            health_info->chargerAcOnline = true;
            health_info->chargerUsbOnline = false;
        }

        int32_t voltage_uv = kDefaultNominal5vMicrovolts;
        if (vbus_mv > 0) {
            voltage_uv = vbus_mv * 1000;
        } else if (dvchg_uv > 0) {
            voltage_uv = dvchg_uv;
        } else if (vta_mv > 0) {
            voltage_uv = vta_mv * 1000;
        } else if (chg_vmax_uv > 0) {
            voltage_uv = chg_vmax_uv;
        } else if (is_pe5) {
            voltage_uv = 10000000;
        } else if (is_hv_fast) {
            voltage_uv = 9000000;
        }

        int32_t current_ua = 0;
        if (tat_ibus_ma > 0) {
            current_ua = tat_ibus_ma * 1000;
        } else if (tat_ita_ma > 0) {
            current_ua = tat_ita_ma * 1000;
        } else if (health_info->batteryCurrentMicroamps > 0 &&
                   health_info->batteryVoltageMillivolts > 0) {
            const int64_t bat_pw = static_cast<int64_t>(health_info->batteryVoltageMillivolts) *
                                   1000LL *
                                   static_cast<int64_t>(health_info->batteryCurrentMicroamps);
            current_ua = static_cast<int32_t>(bat_pw / voltage_uv);
        } else if (is_pe5 || is_hv_fast) {
            int32_t watts = 0;
            if (tat_ta_power >= (is_pe5 ? 20 : 10)) {
                watts = tat_ta_power;
            } else if (adapter_watts > 0 && (hv_bus_active || tat_ta_power <= 0)) {
                watts = adapter_watts;
            } else if (tat_ta_power > 0) {
                watts = tat_ta_power;
            } else {
                watts = is_pe5 ? 33 : 18;
            }
            const int64_t picowatts = static_cast<int64_t>(watts) * kPicowattsPerWatt;
            current_ua = static_cast<int32_t>(picowatts / voltage_uv);
        } else {
            const int32_t ta_power_ua =
                    (tat_ta_power > 0)
                            ? static_cast<int32_t>(
                                      (static_cast<int64_t>(tat_ta_power) * kPicowattsPerWatt) /
                                      voltage_uv)
                            : 0;
            current_ua = std::max(std::max(chg_imax_ua, chg_icl_ua), ta_power_ua);
        }

        if (current_ua > 0) {
            health_info->maxChargingVoltageMicrovolts = voltage_uv;
            health_info->maxChargingCurrentMicroamps = current_ua;
        }
    }

  private:
    bool is_charger_mode_ = false;
};

}  // namespace

#if !CHARGER_FORCE_NO_UI
namespace aidl::android::hardware::health {
class ChargerCallbackImpl : public ChargerCallback {
  public:
    using ChargerCallback::ChargerCallback;
    bool ChargerEnableSuspend() override { return true; }
};
}  // namespace aidl::android::hardware::health
#endif

int main(int argc, char** argv) {
#ifdef __ANDROID_RECOVERY__
    android::base::InitLogging(argv, android::base::KernelLogger);
#endif

    const bool is_charger_mode = (argc >= 2 && argv[1] == kChargerArg);

    auto config = std::make_unique<healthd_config>();
    ::android::hardware::health::InitHealthdConfig(config.get());
    auto binder = ndk::SharedRefBase::make<Kj7Health>(kInstanceName, std::move(config),
                                                      is_charger_mode);

    if (is_charger_mode) {
#if !CHARGER_FORCE_NO_UI
        return ChargerModeMain(
                binder,
                std::make_shared<aidl::android::hardware::health::ChargerCallbackImpl>(binder));
#endif

        LOG(INFO) << "Starting charger mode without UI.";
    } else {
        LOG(INFO) << "Starting health HAL.";
    }

    auto hal_health_loop = std::make_shared<HalHealthLoop>(binder, binder);
    return hal_health_loop->StartLoop();
}
