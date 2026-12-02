// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint64_t
#include <string_view> // string_view
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "tusb.h"
#include "signaletic-midi-parser.h"
#include "built-in-script.h"
#include "clock.h"
#include "console.h"
#include "led.h"
#include "midi-merger.h"
#include "midi-receiver.h"
#include "midi-source.h"
#include "midi-stream.h"
#include "output-pins.h"
#include "rp-pico-flash-driver.hpp"
#include "script-midi-receiver.h"
#include "script-midi-source.h"
#include "script-partition.h"
#include "script-runner.h"
#include "script-startup.h"
#include "script.h"
#include "stored-script.h"
#include "terminal.h"
#include "tread.hpp"
#include "uart-midi-port.h"
#include "usb-midi-device-port.h"
#include "usb-midi-host-port.h"
#include "usb-midi-packet.h"
#include "usb-serial-terminal.h"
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

struct ScriptStorageSubsystem {
    static constexpr size_t NUM_SECTORS = 16;
    static constexpr size_t START_SECTOR =
        PICO_FLASH_SIZE_BYTES / FLASH_SECTOR_SIZE - NUM_SECTORS;

    using Storage = Tread::LeveledStorage<Tread::RPPicoFlashDriver,
        START_SECTOR, NUM_SECTORS>;

    static_assert(StoredScript::MAX_RECORD_SIZE == Storage::maxDataSize,
        "The stored script's buffer must match the largest record in the script partition.");

    Tread::RPPicoFlashDriver flash;
    Storage storage;
    StoredScript storedScript;

    ScriptStorageSubsystem() = default;
    ScriptStorageSubsystem(const ScriptStorageSubsystem&) = delete;

    void init(ScriptPartition partition) {
        flash.init();
        storedScript.init(partition);
    }

    [[nodiscard]] Tread::Status start() {
        return storage.init(&flash);
    }
};

MidiSubsystem midi;
ScriptStorageSubsystem scriptStorage;
USBMidiDevicePortCallbacks& usbMidiDevicePortCallbacks =
    midi.usbDevicePort.callbacks;
USBMidiHostPortCallbacks& usbMidiHostPortCallbacks =
    midi.usbHostPort.callbacks;

LED mainLED;
LED noteLED;
Console console;
ScriptStartup startup;
JSEngine<131072> js;

void configureOutputPin(uint8_t pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
}

void writeOutputPin(uint8_t pin, bool isHigh) {
    gpio_put(pin, isHigh);
}

size_t writeToUART(const uint8_t* bytes, size_t size) {
    return midi.uartPort.write(bytes, size);
}

size_t writeToUSBDevice(const uint8_t* bytes, size_t size) {
    return midi.usbDevicePort.write(bytes, size);
}

size_t writeToUSBHost(const uint8_t* bytes, size_t size) {
    return midi.usbHostPort.write(bytes, size);
}

extern "C" void js_write_console(const char* text, size_t size) {
    console.write(text, size);
}

bool runScript(const char* source, size_t size, const char* name) {
    return !JS_IsException(js.run(source, size, name));
}

Tread::Status readScriptPartition(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    return scriptStorage.storage.read(data, maxSize, bytesRead);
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

    OutputPins outputPins = {configureOutputPin, writeOutputPin};
    mainLED.init(25, outputPins);
    noteLED.init(24, outputPins);

    UARTConfig uartConfig = {
        .uartNum = MIDI_UART_NUM,
        .txGPIO = MIDI_UART_TX_GPIO,
        .rxGPIO = MIDI_UART_RX_GPIO
    };
    midi.init(uartConfig, USB_HOST_DP_GPIO, Script{handleInputMessage});
    console.init(Terminal{USBSerialTerminal::isConnected,
        USBSerialTerminal::write});
    js.init(Clock{time_us_64});
    scriptStorage.init(ScriptPartition{readScriptPartition});
    startup.init(scriptStorage.storedScript, ScriptRunner{runScript}, console,
        std::string_view(BUILT_IN_SCRIPT, sizeof(BUILT_IN_SCRIPT) - 1),
        BUILT_IN_SCRIPT_NAME);

    mainLED.start();
    noteLED.start();
    midi.start();
    Tread::Status storageStatus = scriptStorage.start();

    StoredScriptStatus storedScriptStatus = startup.run(storageStatus);
    if (ScriptStartup::isFailure(storedScriptStatus)) {
        mainLED.blink();
    } else {
        mainLED.on();
    }

    while (true) {
        midi.tick();
        console.tick();
        mainLED.tick(time_us_64());
    }

    noteLED.off();
    mainLED.off();

    return 0;
}
