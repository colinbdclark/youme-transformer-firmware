// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "tusb.h"
#include "signaletic-midi-parser.h"
#include "built-in-script.h"
#include "clock.h"
#include "led.h"
#include "midi-merger.h"
#include "midi-receiver.h"
#include "midi-source.h"
#include "midi-stream.h"
#include "script-midi-receiver.h"
#include "script-midi-source.h"
#include "script.h"
#include "uart-midi-port.h"
#include "usb-midi-device-port.h"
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
        SCRIPT_SOURCE
    };

    UARTMidiPort<SYSEX_BUFFER_SIZE> uartPort;
    USBMidiDevicePort<SYSEX_BUFFER_SIZE, USB_DEVICE_READ_BUFFER_SIZE>
        usbDevicePort;
    USBMidiHostPort<SYSEX_BUFFER_SIZE> usbHostPort;

    MidiMerger uartOutput = {{writeToUART}};
    MidiMerger usbDeviceOutput = {{writeToUSBDevice}};
    MidiMerger usbHostOutput = {{writeToUSBHost}};

    ScriptMidiReceiver uartScriptReceiver;
    ScriptMidiReceiver usbDeviceScriptReceiver;
    ScriptMidiReceiver usbHostScriptReceiver;
    MidiReceiver* usbHostReceivers[CFG_TUH_MIDI][USB_MIDI_HOST_MAX_CABLES] = {};

    ScriptMidiSource<SYSEX_BUFFER_SIZE> uartScriptSource;
    ScriptMidiSource<SYSEX_BUFFER_SIZE> usbDeviceScriptSource;
    ScriptMidiSource<SYSEX_BUFFER_SIZE> usbHostScriptSource;

    MidiSubsystem() = default;
    MidiSubsystem(const MidiSubsystem&) = delete;

    void init(UARTConfig uartConfig, uint8_t usbHostDPPin, Script script) {
        const MidiMerger* const outputs[ScriptMidiReceiver::MAX_OUTPUTS] = {
            &uartOutput, &usbDeviceOutput, &usbHostOutput
        };
        uartScriptReceiver.init("trs", outputs, script);
        usbDeviceScriptReceiver.init("usbDevice", outputs, script);
        usbHostScriptReceiver.init("usbHost", outputs, script);
        for (size_t device = 0; device < CFG_TUH_MIDI; device++) {
            for (size_t cable = 0; cable < USB_MIDI_HOST_MAX_CABLES; cable++) {
                usbHostReceivers[device][cable] = &usbHostScriptReceiver;
            }
        }

        uartScriptSource.init(SCRIPT_SOURCE, &uartOutput);
        usbDeviceScriptSource.init(SCRIPT_SOURCE, &usbDeviceOutput);
        usbHostScriptSource.init(SCRIPT_SOURCE, &usbHostOutput);

        uartPort.init(uartScriptReceiver, uartConfig);
        usbDevicePort.init(usbDeviceScriptReceiver);
        usbHostPort.init(usbHostDPPin, usbHostReceivers);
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
};

MidiSubsystem midi;
USBMidiDevicePortCallbacks& usbMidiDevicePortCallbacks =
    midi.usbDevicePort.callbacks;
USBMidiHostPortCallbacks& usbMidiHostPortCallbacks =
    midi.usbHostPort.callbacks;

LED mainLED;
LED noteLED;
JSEngine<131072> js;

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

void handleInputMessage(const char* input, const uint8_t* message,
    size_t size) {
    updateNoteLED(message, size);

    JSValue args[] = {
        JSMidi::messageEvent(js.ctx, message, size, js_time_stamp(), input)
    };

    js.applyFn("onMIDI", args);
}

void writeFromScriptToUART(const uint8_t* bytes, size_t size) {
    midi.uartScriptSource.write(bytes, size);
}

void writeFromScriptToUSBDevice(const uint8_t* bytes, size_t size) {
    midi.usbDeviceScriptSource.write(bytes, size);
}

void writeFromScriptToUSBHost(const uint8_t* bytes, size_t size) {
    midi.usbHostScriptSource.write(bytes, size);
}

extern "C" JSValue js_sendMIDI(JSContext* ctx, enum js_midi_output output,
    int argc, JSValue* argv) {
    switch (output) {
        case JS_MIDI_OUTPUT_TRS:
            return JSMidi::send(ctx, argc, argv,
                MidiStream{writeFromScriptToUART});
        case JS_MIDI_OUTPUT_USB_DEVICE:
            return JSMidi::send(ctx, argc, argv,
                MidiStream{writeFromScriptToUSBDevice});
        case JS_MIDI_OUTPUT_USB_HOST:
            return JSMidi::send(ctx, argc, argv,
                MidiStream{writeFromScriptToUSBHost});
    }

    return JS_UNDEFINED;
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
    midi.init(uartConfig, USB_HOST_DP_GPIO, Script{handleInputMessage});
    js.init(Clock{time_us_64});

    midi.start();

    js.eval(BUILT_IN_SCRIPT, sizeof(BUILT_IN_SCRIPT) - 1, BUILT_IN_SCRIPT_NAME);
    mainLED.on();

    while (true) {
        midi.tick();
    }

    noteLED.off();
    mainLED.off();

    return 0;
}
