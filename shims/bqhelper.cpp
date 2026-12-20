/*
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <android/hardware/graphics/bufferqueue/1.0/IGraphicBufferProducer.h>
#include <utils/StrongPointer.h>

using HGraphicBufferProducerV1_0 = ::android::hardware::graphics::bufferqueue::V1_0::IGraphicBufferProducer;

namespace android {
class GraphicBufferSource {
  public:
    sp<HGraphicBufferProducerV1_0> getHGraphicBufferProducer_V1_0() const;
};
}  // namespace android

namespace kj7_shim {

android::sp<HGraphicBufferProducerV1_0> getHGraphicBufferProducer(
        const android::GraphicBufferSource* self)
        asm("_ZNK7android19GraphicBufferSource25getHGraphicBufferProducerEv");
android::sp<HGraphicBufferProducerV1_0> getHGraphicBufferProducer(
        const android::GraphicBufferSource* self) {
    return self->getHGraphicBufferProducer_V1_0();
}

}  // namespace kj7_shim
