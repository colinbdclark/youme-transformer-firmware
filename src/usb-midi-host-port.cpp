// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include "usb-midi-host-port.h"

// TinyUSB calls this from tuh_task() in the main loop when a MIDI device is unplugged.
void tuh_midi_umount_cb(uint8_t idx) {
    usbMidiHostPortCallbacks.onUnmount(idx);
}
