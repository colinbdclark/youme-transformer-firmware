// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include "usb-midi-device-port.h"

/**
 * Called when a device is mounted by TinyUSB.
 *
 * TinyUSB calls this from tud_task() in the main loop whenever a USB host configures the device.
 */
void tud_mount_cb(void) {
    usbMidiDevicePortCallbacks.onMount();
}
