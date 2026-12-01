// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#ifndef SIG_MIDI_PARSER_H
#define SIG_MIDI_PARSER_H

#include <stddef.h> // size_t
#include <stdbool.h> // bool, false
#include <stdint.h> // uint8_t, uint32_t

#ifdef __cplusplus
extern "C" {
#endif

enum sig_MidiParser_Status {
    sig_MidiParser_Status_SUCCESS = 0,
    sig_MidiParser_Status_BUFFER_TOO_SMALL,
    sig_MidiParser_Status_NULL_BUFFER,
    sig_MidiParser_Status_NULL_CALLBACK
};

/**
 * MIDI Status Byte Constants
 *
 * These constants define commonly-used MIDI status bytes.
 * Channel messages use the format: MESSAGE_TYPE | channel (0-15)
 */
#define sig_MIDI_STATUS_NOTE_OFF 0x80
#define sig_MIDI_STATUS_NOTE_ON 0x90
#define sig_MIDI_STATUS_POLY_AFTERTOUCH 0xA0
#define sig_MIDI_STATUS_CONTROL_CHANGE 0xB0
#define sig_MIDI_STATUS_PROGRAM_CHANGE 0xC0
#define sig_MIDI_STATUS_CHANNEL_AFTERTOUCH 0xD0
#define sig_MIDI_STATUS_PITCH_BEND 0xE0
#define sig_MIDI_STATUS_SYSEX_START 0xF0
#define sig_MIDI_STATUS_SYSEX_END 0xF7
#define sig_MIDI_STATUS_MTC_QUARTER_FRAME 0xF1
#define sig_MIDI_STATUS_SONG_POSITION 0xF2
#define sig_MIDI_STATUS_SONG_SELECT 0xF3
#define sig_MIDI_STATUS_TUNE_REQUEST 0xF6
#define sig_MIDI_STATUS_TIMING_CLOCK 0xF8
#define sig_MIDI_STATUS_START 0xFA
#define sig_MIDI_STATUS_CONTINUE 0xFB
#define sig_MIDI_STATUS_STOP 0xFC
#define sig_MIDI_STATUS_ACTIVE_SENSING 0xFE
#define sig_MIDI_STATUS_SYSTEM_RESET 0xFF

#define sig_MIDI_MAX_MESSAGE_SIZE 3

/**
 * Helper macro for creating a channel message status byte.
 *
 * @param msgType Message type constant
 * @param channel Channel number (0-15)
 * @return A complete status byte for the specified message type and channel
 */
#define sig_MIDI_CHANNEL_MESSAGE(msgType, channel) ((msgType) | ((channel) & 0x0F))

/**
 * Helper macro for extracting the message type from a status byte.
 *
 * @param statusByte A channel message status byte (0x80-0xEF)
 * @return The message type (high nibble)
 */
#define sig_MIDI_MESSAGE_TYPE(statusByte) ((statusByte) & 0xF0)

/**
 * Helper macro for extracting the channel from a channel message status byte.
 *
 * @param statusByte A channel message status byte (0x80-0xEF)
 * @return The channel number (0-15)
 */
#define sig_MIDI_CHANNEL(statusByte) ((statusByte) & 0x0F)

/**
 * @brief Checks if a MIDI message is a Note On message.
 *
 * @param message the MIDI message buffer
 * @param size the size of the message in bytes
 * @return true if the message is a Note On message
 */
inline bool sig_MidiParser_isNoteOn(const uint8_t* message, size_t size);

/**
 * @brief Checks if a MIDI message is a Note Off message.
 *
 * @param message the MIDI message buffer
 * @param size the size of the message in bytes
 * @return true if the message is a Note Off message
 */
inline bool sig_MidiParser_isNoteOff(const uint8_t* message, size_t size);

struct sig_MidiParser_Callbacks;

/**
 * @brief Message callback that is invoked when a complete,
 * non-SysEx MIDI message is parsed.
 *
 * The data passed to the callbacks is valid until the
 * callback returns or feeds bytes to the parser.
 */
typedef void (*sig_MidiParser_MessageCallback)(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size);

/**
 * @brief A message callback that does nothing.
 */
void sig_MidiParser_noOpMessageCallback(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size);

/**
 * @brief Sysex streaming callback.
 *
 * This callback will be invoked when chunks of SysEx data are received.
 *
 * @param self the callbacks passed during parser initialization
 * @param sysexData a pointer to the SysEx data chunk
 * @param size the size of the SysEx data chunk
 */
typedef void (*sig_MidiParser_SysexChunkCallback)(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size);

/**
 * @brief End of Sysex transmission callback.
 *
 * This callback will be invoked once per SysEx transmission with the final chunk of data,
 * after all other chunk callbacks have fired.
 *
 * If a status byte or sig_MidiParser_reset() interrupts a SysEx message,
 * the final chunk will not end with End of Exclusive (0xF7),
 * and it may be empty.
 *
 * @param self the callbacks passed during parser initialization
 * @param sysexData a pointer to the final chunk of SysEx data
 * @param size the size of the final chunk in bytes
 */
typedef void (*sig_MidiParser_SysexEndCallback)(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size);

/**
 * @brief A sysex chunk callback that does nothing.
 */
void sig_MidiParser_noOpSysexCallback(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size);

/**
 * @brief A sysex end callback that does nothing.
 */
void sig_MidiParser_noOpSysexEndCallback(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size);

struct sig_MidiParser_Callbacks {
    sig_MidiParser_MessageCallback onMessage;
    sig_MidiParser_SysexChunkCallback onSysexChunk;
    sig_MidiParser_SysexEndCallback onSysexEnd;
};

/**
 * MIDI Parser reads incoming MIDI bytes and invokes callbacks
 * when complete messages have been parsed.
 *
 * Includes streaming support for System Exclusive messages.
 */
struct sig_MidiParser {
    struct sig_MidiParser_Callbacks* callbacks;

    uint8_t runningStatusByte;
    uint8_t message[sig_MIDI_MAX_MESSAGE_SIZE];
    uint32_t msgLen;
    uint32_t expectedDataBytes;

    bool isParsingSysex;
    uint8_t* sysexBuffer;
    size_t sysexBufferSize;
    size_t sysexWriteIdx;

    uint8_t realtimeByte;
};

/**
 * @brief Resets the parser's state and clears all message buffers.
 *
 * If a SysEx message is in progress, this function will send its final chunk
 * to the SysEx end callback.
 */
inline void sig_MidiParser_reset(struct sig_MidiParser* self);

/**
 * @brief Initializes the MIDI parser.
 *
 * The SysEx buffer and the callbacks must outlive the parser.
 * If this function does not return sig_MidiParser_Status_SUCCESS,
 * the parser should not be used.
 *
 * @param self the parser instance.
 * @param sysexBuffer the buffer that the parser stores SysEx data in
 * @param sysexBufferSize the size of the SysEx buffer in bytes
 * @param callbacks the callbacks to invoke when MIDI messages and SysEx data are received
 * @return the status code
 */
enum sig_MidiParser_Status sig_MidiParser_init(struct sig_MidiParser* self,
    uint8_t* sysexBuffer, size_t sysexBufferSize,
    struct sig_MidiParser_Callbacks* callbacks);

/**
 * @brief Determines the size of a message from its status byte.
 *
 * This function will return 0 for any messages that do not have
 * data bytes as well as for system exclusive messages, which have
 * an indeterminate length.
 *
 * @param status the message's status bytes
 * @return the size of the message in bytes
 */
inline uint8_t sig_MidiParser_messageDataSize(uint8_t status);

/**
 * @brief Unsupported, non-API function.
 */
void sig_MidiParser_startSysexMessage(
    struct sig_MidiParser* self,
    uint8_t byte);

/**
 * @brief Unsupported, non-API function.
 */
void sig_MidiParser_endSysexMessage(
    struct sig_MidiParser* self);

/**
 * @brief Unsupported, non-API function.
 */
void sig_MidiParser_handleSysexByte(
    struct sig_MidiParser* self, uint8_t byte);

/**
 * @brief Unsupported, non-API function.
 */
void sig_MidiParser_handleNonRealtimeStatusByte(struct sig_MidiParser* self,
    uint8_t byte);

/**
 * @brief Unsupported, non-API function.
 */
void sig_MidiParser_handleDataByte(struct sig_MidiParser* self,
    uint8_t byte);

/**
 * @brief Unsupported, non-API function.
 */
void sig_MidiParser_handleRealtimeByte(struct sig_MidiParser* self,
    uint8_t byte);

/**
 * @brief Feeds a midi byte to the parser.
 *
 * @param self the parser instance
 * @param byte the MIDI byte
 */
void sig_MidiParser_feedByte(struct sig_MidiParser* self, uint8_t byte);

/**
 * @brief Feeds a buffer of MIDI bytes to the parser.
 *
 * @param self the parser instance
 * @param buffer pointer to a buffer of MIDI bytes to parse
 * @param len length of the buffer in bytes
 */
// Not declared as inline so that the compiler can inline feedByte() and its helper functions.
void sig_MidiParser_feedBytes(struct sig_MidiParser* self,
    const uint8_t* buffer, size_t len);

/*******************************
 * Inline function definitions *
 *******************************/

inline uint8_t sig_MidiParser_messageDataSize(uint8_t status) {
    // Not a status byte.
    if (status < 0x80) {
        return 0;
    }

    // Note on, Note off, Poly key pressure, Control change
    if (status <= 0xBF) {
        return 2;
    }

    // Program Change, Channel Pressure
    if (status <= 0xDF) {
        return 1;
    }

    // Pitch Bend
    if (status <= 0xEF) {
        return 2;
    }

    // System Messages
    switch (status) {
        // System Exclusive (variable length, handled specially)
        case 0xF0:
            return 0;
        // Time Code Quarter Frame
        case 0xF1:
            return 1;
        // Song Position Pointer
        case 0xF2:
            return 2;
        // Song Select
        case 0xF3:
            return 1;
        // Reserved
        case 0xF4:
        case 0xF5:
            return 0;
        // Tune Request
        case 0xF6:
            return 0;
        // System Exclusive End
        case 0xF7:
            return 0;
        // Timing Clock
        case 0xF8:
        // Reserved
        case 0xF9:
        // Start
        case 0xFA:
        // Continue
        case 0xFB:
        // Stop
        case 0xFC:
        // Reserved
        case 0xFD:
        // Active Sensing
        case 0xFE:
        // System Reset
        case 0xFF:
            return 0;
        default:
            return 0;
    }
}

inline void sig_MidiParser_reset(struct sig_MidiParser* self) {
    self->runningStatusByte = 0;
    self->msgLen = 0;
    self->expectedDataBytes = 0;

    if (self->isParsingSysex) {
        sig_MidiParser_endSysexMessage(self);
    }
}

inline bool sig_MidiParser_isNoteOn(const uint8_t* message, size_t size) {
    return size == 3 &&
        sig_MIDI_MESSAGE_TYPE(message[0]) == sig_MIDI_STATUS_NOTE_ON &&
        message[2] > 0;
}

inline bool sig_MidiParser_isNoteOff(const uint8_t* message, size_t size) {
    if (size != 3) {
        return false;
    }

    uint8_t type = sig_MIDI_MESSAGE_TYPE(message[0]);

    return type == sig_MIDI_STATUS_NOTE_OFF ||
        (type == sig_MIDI_STATUS_NOTE_ON && message[2] == 0);
}

#ifdef __cplusplus
}
#endif

#endif // SIG_MIDI_PARSER_H
