/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <gtest/gtest.h>

#include "ChargingInfo.h"

namespace kj7 {
namespace {

TEST(ChargingInfo, DcpUsesInputLimit) {
    ChargerReadings r;
    r.online = 1;
    r.usbType = "Unknown SDP [DCP] CDP C PD PD_DRP";
    r.vendorType = "DCP";
    r.vbusMv = 4995;
    r.inputLimitUa = 1050000;
    ChargingInfo info{false, true, false, 5000000, 631428};
    UpdateChargingInfo(r, &info);
    EXPECT_TRUE(info.acOnline);
    EXPECT_FALSE(info.usbOnline);
    EXPECT_EQ(info.maxVoltageUv, 4995000);
    EXPECT_EQ(info.maxCurrentUa, 1050000);
}

TEST(ChargingInfo, UnplugDiscardsStaleVendorTypeAndCapabilities) {
    ChargerReadings r;
    r.online = 0;
    r.vendorType = "RFC";
    r.maxVoltageUv = 10000000;
    r.maxCurrentUa = 3300000;
    ChargingInfo info{true, true, false, 10000000, 3300000};
    UpdateChargingInfo(r, &info);
    EXPECT_FALSE(info.acOnline);
    EXPECT_FALSE(info.usbOnline);
    EXPECT_EQ(info.maxVoltageUv, 0);
    EXPECT_EQ(info.maxCurrentUa, 0);
}

TEST(ChargingInfo, ActiveUsbTagWinsOverStaleVendorProtocol) {
    ChargerReadings r;
    r.online = 1;
    r.usbType = "Unknown [SDP] DCP CDP C PD PD_DRP";
    r.vendorType = "RFC";
    r.maxVoltageUv = 5000000;
    r.maxCurrentUa = 500000;
    ChargingInfo info{true, false, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_FALSE(info.acOnline);
    EXPECT_TRUE(info.usbOnline);
    EXPECT_EQ(info.maxCurrentUa, 500000);
}

TEST(ChargingInfo, PdPreservesDriverMaximaAndHonorsLowerInputLimit) {
    ChargerReadings r;
    r.online = 1;
    r.usbType = "Unknown SDP DCP CDP C [PD] PD_DRP";
    r.maxVoltageUv = 9000000;
    r.maxCurrentUa = 3000000;
    r.inputLimitUa = 2000000;
    r.vbusMv = 8800;
    ChargingInfo info{false, true, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_TRUE(info.acOnline);
    EXPECT_EQ(info.maxVoltageUv, 9000000);
    EXPECT_EQ(info.maxCurrentUa, 2000000);
}

TEST(ChargingInfo, InvalidTelemetryDoesNotBecomeChargingPower) {
    ChargerReadings r;
    r.online = 1;
    r.vendorType = "RFC";
    r.maxVoltageUv = -95;
    r.maxCurrentUa = -95;
    r.inputLimitUa = -1;
    r.vbusMv = INT32_MAX;
    ChargingInfo info{false, true, false, 10000000, 3300000};
    UpdateChargingInfo(r, &info);
    EXPECT_EQ(info.maxVoltageUv, 0);
    EXPECT_EQ(info.maxCurrentUa, 0);
}

TEST(ChargingInfo, MissingOnlineFallsBackToFrameworkConnection) {
    ChargerReadings r;
    r.vendorType = "DCP";
    r.inputLimitUa = 1000000;
    r.vbusMv = 5000;
    ChargingInfo info{false, true, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_TRUE(info.acOnline);
    EXPECT_EQ(info.maxCurrentUa, 1000000);
}

TEST(ChargingInfo, VendorTypeAloneCannotCreateAnOnlineCharger) {
    ChargerReadings r;
    r.vendorType = "RFC";
    r.inputLimitUa = 3000000;
    ChargingInfo info{false, false, false, 10000000, 3300000};
    UpdateChargingInfo(r, &info);
    EXPECT_FALSE(info.acOnline);
    EXPECT_EQ(info.maxCurrentUa, 0);
}

TEST(ChargingInfo, WirelessReportingSurvivesWiredUnplug) {
    ChargerReadings r;
    r.online = 0;
    ChargingInfo info{true, false, true, 5000000, 1000000};
    UpdateChargingInfo(r, &info);
    EXPECT_FALSE(info.acOnline);
    EXPECT_EQ(info.maxVoltageUv, 5000000);
    EXPECT_EQ(info.maxCurrentUa, 1000000);
}

TEST(ChargingInfo, Pe5WithoutDriverMaximumReportsUnknownCurrent) {
    ChargerReadings r;
    r.online = 1;
    r.vendorType = "RFC";
    r.vbusMv = 10000;
    r.inputLimitUa = 100000;
    ChargingInfo info{false, true, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_TRUE(info.acOnline);
    EXPECT_EQ(info.maxVoltageUv, 10000000);
    EXPECT_EQ(info.maxCurrentUa, 0);
}

TEST(ChargingInfo, StalePe5AtFiveVoltsUsesSwitchingLimit) {
    ChargerReadings r;
    r.online = 1;
    r.vendorType = "RFC";
    r.vbusMv = 5000;
    r.inputLimitUa = 1000000;
    ChargingInfo info{false, true, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_EQ(info.maxCurrentUa, 1000000);
}

TEST(ChargingInfo, ElevatedVbusAloneKeepsSwitchingLimit) {
    ChargerReadings r;
    r.online = 1;
    r.vendorType = "DCP";
    r.vbusMv = 9000;
    r.inputLimitUa = 1000000;
    ChargingInfo info{false, true, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_EQ(info.maxCurrentUa, 1000000);
}

TEST(ChargingInfo, PpsUsesChargePumpWithoutReadingAlgorithmReadiness) {
    ChargerReadings r;
    r.online = 1;
    r.vendorType = "PD_PPS";
    r.vbusMv = 10000;
    r.inputLimitUa = 1000000;
    ChargingInfo info{true, false, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_EQ(info.maxCurrentUa, 0);
}

TEST(ChargingInfo, UsbHostTypeRejectsContradictoryFastChargeProtocol) {
    ChargerReadings r;
    r.online = 1;
    r.usbType = "Unknown [SDP] DCP CDP C PD PD_DRP";
    r.vendorType = "RFC";
    r.vbusMv = 9000;
    r.maxCurrentUa = 500000;
    ChargingInfo info{true, false, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_TRUE(info.usbOnline);
    EXPECT_EQ(info.maxCurrentUa, 500000);
}

TEST(ChargingInfo, Pe5PreservesDriverCurrentMaximum) {
    ChargerReadings r;
    r.online = 1;
    r.usbType = "Unknown SDP [DCP] CDP C PD PD_DRP";
    r.vendorType = "RFC";
    r.vbusMv = 9000;
    r.maxCurrentUa = 3000000;
    r.inputLimitUa = 100000;
    ChargingInfo info{false, true, false, 0, 0};
    UpdateChargingInfo(r, &info);
    EXPECT_TRUE(info.acOnline);
    EXPECT_EQ(info.maxCurrentUa, 3000000);
}

}  // namespace
}  // namespace kj7
