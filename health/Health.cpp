/*
 * Copyright (C) 2021 The Android Open Source Project
 * Copyright (C) 2022 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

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

#include "ChargingInfo.h"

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

constexpr const char* kTranBatteryCyclePath = "/sys/devices/platform/charger/tran_battery_cycle";
constexpr const char* kChargerOnlinePath = "/sys/class/power_supply/charger/online";
constexpr const char* kChargerUsbTypePath = "/sys/class/power_supply/charger/usb_type";
constexpr const char* kChargerVoltageMaxPath = "/sys/class/power_supply/charger/voltage_max";
constexpr const char* kChargerCurrentMaxPath = "/sys/class/power_supply/charger/current_max";
constexpr const char* kChargerInputLimitPath =
        "/sys/class/power_supply/charger/input_current_limit";
constexpr const char* kAdcChargerVoltagePath = "/sys/devices/platform/charger/ADC_Charger_Voltage";
constexpr const char* kTatChgTypePath = "/sys/class/power_supply/tran-auto-test/chg_type";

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

        kj7::ChargerReadings readings;
        if (!ReadSysfsInt(kChargerOnlinePath, &readings.online)) {
            ReadSysfsInt("/sys/class/power_supply/primary_chg/online", &readings.online);
        }
        if (!ReadSysfsString(kChargerUsbTypePath, &readings.usbType)) {
            std::string ptype;
            if (ReadSysfsString("/sys/class/power_supply/primary_chg/type", &ptype)) {
                if (ptype == "USB_DCP") readings.usbType = "[DCP]";
                else if (ptype == "USB_CDP") readings.usbType = "[CDP]";
                else if (ptype == "USB_PD") readings.usbType = "[PD]";
                else if (ptype == "USB") readings.usbType = "[SDP]";
            }
        }
        if (!ReadSysfsString(kTatChgTypePath, &readings.vendorType)) {
            int32_t dvchg_online = 0;
            std::string chg_mode;
            ReadSysfsInt("/sys/class/power_supply/primary_dvchg/online", &dvchg_online);
            ReadSysfsString("/sys/devices/platform/charger/Charging_mode", &chg_mode);
            if (dvchg_online == 1 || chg_mode == "P5" || chg_mode == "P5P") {
                readings.vendorType = "RFC";
            }
        }
        ReadSysfsInt(kChargerVoltageMaxPath, &readings.maxVoltageUv);
        if (!ReadSysfsInt(kChargerCurrentMaxPath, &readings.maxCurrentUa)) {
            ReadSysfsInt("/sys/class/power_supply/primary_chg/constant_charge_current",
                         &readings.maxCurrentUa);
        }
        if (!ReadSysfsInt(kChargerInputLimitPath, &readings.inputLimitUa)) {
            ReadSysfsInt("/sys/class/power_supply/primary_chg/input_current_limit",
                         &readings.inputLimitUa);
        }
        ReadSysfsInt(kAdcChargerVoltagePath, &readings.vbusMv);

        kj7::ChargingInfo charging{
                health_info->chargerAcOnline,
                health_info->chargerUsbOnline,
                health_info->chargerWirelessOnline || health_info->chargerDockOnline,
                health_info->maxChargingVoltageMicrovolts,
                health_info->maxChargingCurrentMicroamps,
        };
        kj7::UpdateChargingInfo(readings, &charging);
        health_info->chargerAcOnline = charging.acOnline;
        health_info->chargerUsbOnline = charging.usbOnline;
        health_info->maxChargingVoltageMicrovolts = charging.maxVoltageUv;
        health_info->maxChargingCurrentMicroamps = charging.maxCurrentUa;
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
