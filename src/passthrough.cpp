// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t, strlen
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "tusb.h"
#include "signaletic-midi-parser.h"
#include "led.h"
#include "midi-input-source.h"
#include "midi-input.h"
#include "midi-merger.h"
#include "midi-source.h"
#include "uart-midi-port.h"
#include "usb-midi-device-port.h"
#include "usb-midi-host-inputs.h"
#include "usb-midi-host-port.h"
#include "usb-midi-packet.h"
#include "js-engine.h"
#include "js-midi.h"
#include "js-stdlib.h"

#define CPU_CLOCK_SPEED_KHZ 240000

#define MIDI_UART_NUM 1
#define MIDI_UART_TX_GPIO 4
#define MIDI_UART_RX_GPIO 5
#define USB_HOST_DP_GPIO 12

size_t writeToUART(const uint8_t* bytes, size_t size);
size_t writeToUSBDevice(const uint8_t* bytes, size_t size);
size_t writeToUSBHost(const uint8_t* bytes, size_t size);

struct MidiSubsystem {
    static constexpr size_t SYSEX_BUFFER_SIZE = 32;
    static constexpr size_t USB_DEVICE_READ_BUFFER_SIZE = 4;

    static_assert(SYSEX_BUFFER_SIZE + 1 <= MidiMerger::MAX_ENTRY_LENGTH,
        "A merger entry must be large enough to fit a SysEx chunk and an End of Exclusive message.");
    static_assert(MidiSource::queueSpaceNeededToParse(
        USB_DEVICE_READ_BUFFER_SIZE, SYSEX_BUFFER_SIZE) <=
        MidiMerger::QUEUE_SIZE,
        "A merger queue must be large enough for the MIDI parsed from a full USB device read buffer.");
    static_assert(MidiSource::queueSpaceNeededToParse(
        USBMidiPacket::MAX_MIDI_SIZE, SYSEX_BUFFER_SIZE) <=
        MidiMerger::QUEUE_SIZE,
        "A merger queue must be large enough to fit the MIDI data contained in a USB MIDI packet.");

    enum SourceID : uint8_t {
        UART_SOURCE,
        USB_DEVICE_SOURCE,
        SCRIPT_SOURCE,
        FIRST_USB_HOST_SOURCE
    };

    static_assert(FIRST_USB_HOST_SOURCE +
        CFG_TUH_MIDI * USB_MIDI_HOST_MAX_CABLES <= 256,
        "Every host device and cable needs a distinct source ID and it must fit in one byte.");

    UARTMidiPort<SYSEX_BUFFER_SIZE> uartPort;
    USBMidiDevicePort<SYSEX_BUFFER_SIZE, USB_DEVICE_READ_BUFFER_SIZE>
        usbDevicePort;
    USBMidiHostPort<SYSEX_BUFFER_SIZE> usbHostPort;

    MidiMerger uartOutput = {{writeToUART}};
    MidiMerger usbDeviceOutput = {{writeToUSBDevice}};
    MidiMerger usbHostOutput = {{writeToUSBHost}};

    MidiInputSource uartInput;
    MidiInputSource usbDeviceInput;
    USBMidiHostInputs<CFG_TUH_MIDI, USB_MIDI_HOST_MAX_CABLES> usbHostInputs;
    MidiInputSource scriptInput;

    MidiInput<SYSEX_BUFFER_SIZE> scriptParser;

    MidiSubsystem() = default;
    MidiSubsystem(const MidiSubsystem&) = delete;

    void init(UARTConfig uartConfig, uint8_t usbHostDPPin,
        void (*onInputMessage)(const uint8_t* message, size_t size)) {
        MidiSource uartSource = {UART_SOURCE,
            {&uartOutput, &usbDeviceOutput, &usbHostOutput}, onInputMessage};
        MidiSource usbDeviceSource = {USB_DEVICE_SOURCE,
            {&uartOutput, &usbHostOutput}, onInputMessage};
        MidiSource scriptSource = {SCRIPT_SOURCE,
            {&uartOutput, &usbDeviceOutput, &usbHostOutput}};
        MidiSource usbHostSource = {FIRST_USB_HOST_SOURCE,
            {&uartOutput, &usbDeviceOutput}, onInputMessage};

        uartInput.init(uartSource);
        usbDeviceInput.init(usbDeviceSource);
        scriptInput.init(scriptSource);
        usbHostInputs.init(usbHostSource);
        uartPort.init(uartInput.receiver, uartConfig);
        usbDevicePort.init(usbDeviceInput.receiver);
        usbHostPort.init(usbHostDPPin, usbHostInputs.receivers);
        scriptParser.init(scriptInput.receiver);
    }

    void start() {
        usbDevicePort.start();
        usbHostPort.start();
    }

    void tick() {
        uartPort.tick();
        usbDevicePort.tick();
        usbHostPort.tick();
        uartOutput.tick();
        usbDeviceOutput.tick();
        usbHostOutput.tick();
    }

    void writeFromScript(const uint8_t* bytes, size_t size) {
        scriptParser.parse(bytes, size);
    }
};

MidiSubsystem midi;
USBMidiDevicePortCallbacks& usbMidiDevicePortCallbacks =
    midi.usbDevicePort.callbacks;
USBMidiHostPortCallbacks& usbMidiHostPortCallbacks =
    midi.usbHostPort.callbacks;

LED mainLED;
LED noteLED;
JSEngine<8192> js;
const char* src = "function onMIDI(event) {"
    "var data = event.data; var type = data[0] & 0xF0;"
    "if (type === 0x80 || type === 0x90) {"
    "console.log('JS:', data[0], data[1], data[2]); } }";

size_t writeToUART(const uint8_t* bytes, size_t size) {
    return midi.uartPort.write(bytes, size);
}

size_t writeToUSBDevice(const uint8_t* bytes, size_t size) {
    return midi.usbDevicePort.write(bytes, size);
}

size_t writeToUSBHost(const uint8_t* bytes, size_t size) {
    return midi.usbHostPort.write(bytes, size);
}

void updateNoteLED(const uint8_t* message, size_t size) {
    if (sig_MidiParser_isNoteOn(message, size)) {
        noteLED.on();
    } else if (sig_MidiParser_isNoteOff(message, size)) {
        noteLED.off();
    }
}

void handleInputMessage(const uint8_t* message, size_t size) {
    updateNoteLED(message, size);

    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, message, size, js_time_stamp())
    };

    js.applyFn("onMIDI", args);
}

void writeFromScript(const uint8_t* bytes, size_t size) {
    midi.writeFromScript(bytes, size);
}

extern "C" JSValue js_sendMIDI(JSContext* ctx, int argc, JSValue* argv) {
    return JSMidi::send(ctx, argc, argv, writeFromScript);
}

int main() {
    set_sys_clock_khz(CPU_CLOCK_SPEED_KHZ, true);

    mainLED.init(25);
    noteLED.init(24);

    UARTConfig uartConfig = {
        .uartNum = MIDI_UART_NUM,
        .txGPIO = MIDI_UART_TX_GPIO,
        .rxGPIO = MIDI_UART_RX_GPIO
    };
    midi.init(uartConfig, USB_HOST_DP_GPIO, handleInputMessage);
    js.init();

    midi.start();

    js.eval(src, strlen(src));
    mainLED.on();

    while (true) {
        midi.tick();
    }

    noteLED.off();
    mainLED.off();

    return 0;
}
