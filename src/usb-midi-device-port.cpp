#include "usb-midi-device-port.h"

/**
 * Called when a device is mounted by TinyUSB.
 *
 * TinyUSB calls this from tud_task() in the main loop whenever a USB host configures the device.
 */
void tud_mount_cb(void) {
    usbMidiDevicePortCallbacks.onMount();
}
