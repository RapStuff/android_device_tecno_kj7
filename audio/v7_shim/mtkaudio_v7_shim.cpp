#include <cstddef>
#include <cstdint>
#include <cstring>
#include <dlfcn.h>
#include <system/audio.h>

static_assert(offsetof(playback_track_metadata_v7_t, codec_provenance) == 272,
              "Unexpected legacy playback_track_metadata_v7 layout");
static_assert(sizeof(playback_track_metadata_v7_t) == 336,
              "Unexpected A17 playback_track_metadata_v7 size");

namespace {

constexpr size_t kLegacyTrackSize = 272;

struct LibcxxVectorRaw {
    uintptr_t begin;
    uintptr_t end;
    uintptr_t end_cap;
};

using SourceMetadataToHalV7Fn = int32_t (*)(const void*, bool, void*);

SourceMetadataToHalV7Fn ResolveRealFn() {
    static SourceMetadataToHalV7Fn real_fn = []() -> SourceMetadataToHalV7Fn {
        void* handle = dlopen("android.hardware.audio@7.0-util.so", RTLD_LAZY | RTLD_LOCAL);
        if (!handle) {
            return nullptr;
        }
        return reinterpret_cast<SourceMetadataToHalV7Fn>(dlsym(
                handle,
                "_ZN7android8hardware5audio4V7_014implementation9CoreUtils21sourceMetadataToHalV7E"
                "RKNS1_6common4V7_014SourceMetadataEbPNSt3__16vectorI26playback_track_metadata_v7N"
                "SA_9allocatorISC_EEEE"));
    }();
    return real_fn;
}

}  // namespace

extern "C" __attribute__((visibility("default"))) void kj7_audio_v7_shim_init(void) {}

extern "C" __attribute__((visibility("default"))) int32_t
_ZN7android8hardware5audio4V7_014implementation9CoreUtils21sourceMetadataToHalV7ERKNS1_6common4V7_014SourceMetadataEbPNSt3__16vectorI26playback_track_metadata_v7NSA_9allocatorISC_EEEE(
        const void* source_metadata, bool ignore_non_vendor_tags, void* hal_tracks) {
    auto real_fn = ResolveRealFn();
    if (!real_fn) {
        return -38;  // INVALID_OPERATION
    }
    const int32_t status = real_fn(source_metadata, ignore_non_vendor_tags, hal_tracks);
    if (hal_tracks != nullptr) {
        auto* vec = reinterpret_cast<LibcxxVectorRaw*>(hal_tracks);
        if (vec->begin != 0 && vec->end > vec->begin) {
            const size_t byte_len = vec->end - vec->begin;
            const size_t count = byte_len / sizeof(playback_track_metadata_v7_t);
            if (count * sizeof(playback_track_metadata_v7_t) == byte_len) {
                auto* base = reinterpret_cast<uint8_t*>(vec->begin);
                // Prebuilt MediaTek HIDL 7.0 HAL expects 272-byte playback_track_metadata_v7
                // without A17's trailing codec_provenance field.
                for (size_t i = 1; i < count; ++i) {
                    std::memmove(base + i * kLegacyTrackSize,
                                 base + i * sizeof(playback_track_metadata_v7_t),
                                 kLegacyTrackSize);
                }
                vec->end = vec->begin + count * kLegacyTrackSize;
            }
        }
    }
    return status;
}
