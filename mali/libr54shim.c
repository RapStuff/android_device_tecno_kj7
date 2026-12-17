/*
 * libr54shim - stub the three symbols Mali r54p1's userspace driver imports
 * that the stock Android 12 MT6789 vendor libged/libgpu_aux do not export:
 *   - ged_fr_swd_mark_frame (libged)
 *   - ged_fr_swd_frame_destroy (libged)
 *   - GpuAuxBlitAHardwareBuffer (libgpu_aux)
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (C) 2026 The LineageOS Project
 */

#include <log/log.h>

#define EXPORT __attribute__((visibility("default"), used))

static void r54shim_log_once(volatile char *seen, const char *what)
{
    if (*seen)
        return;
    *seen = 1;
    ALOGW("r54shim: %s stub hit (logged once)", what);
}

EXPORT void ged_fr_swd_mark_frame(void *a, void *b, void *c, void *d)
{
    static volatile char seen;
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    r54shim_log_once(&seen, "ged_fr_swd_mark_frame");
}

EXPORT void ged_fr_swd_frame_destroy(void *a, void *b, void *c, void *d)
{
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    ALOGW("r54shim: ged_fr_swd_frame_destroy stub hit");
}

EXPORT int GpuAuxBlitAHardwareBuffer(void *a, void *b, void *c, void *d)
{
    (void)a;
    (void)b;
    (void)c;
    (void)d;
    ALOGE("r54shim: GpuAuxBlitAHardwareBuffer stub hit");
    return -1;
}
