#!/bin/sh

if [ "$1" = "--usb" ]; then
    usb=true
    shift
fi

if [ -z "$1" ]; then
    echo "Error: No firmware file specified."
    echo "Usage: $0 [--usb] <firmware-file>.elf"
    exit 1
fi

if [ "$usb" = true ]; then
    exec "$(dirname "$0")/lib/on-device-testing/pico/flash.sh" --usb \
        --usb-id 'cafe:*' "$1"
fi

# Use reset halt rather than reset exit: halting the CPU drops the USB D+
# pullup immediately, giving the host time to register a disconnect before
# the firmware re-initialises USB on resume.
$PICO_OPENOCD_PATH/openocd -s $PICO_OPENOCD_PATH/scripts \
    -f interface/cmsis-dap.cfg -f target/rp2350.cfg \
    -c "adapter speed 5000" \
    -c "program $1 verify" \
    -c "reset halt" \
    -c "sleep 1500" \
    -c "resume" \
    -c "shutdown"
