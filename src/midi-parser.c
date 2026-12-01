// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include "midi-parser.h"

extern inline bool sig_MidiParser_isNoteOn(const uint8_t* message, size_t size);

extern inline bool sig_MidiParser_isNoteOff(const uint8_t* message, size_t size);

extern inline uint8_t sig_MidiParser_messageDataSize(uint8_t status);

extern inline void sig_MidiParser_reset(struct sig_MidiParser* self);

void sig_MidiParser_noOpMessageCallback(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* message, size_t size) {
    (void)self;
    (void)message;
    (void)size;
}

void sig_MidiParser_noOpSysexCallback(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    (void)self;
    (void)sysexData;
    (void)size;
}

void sig_MidiParser_noOpSysexEndCallback(
    struct sig_MidiParser_Callbacks* self,
    const uint8_t* sysexData, size_t size) {
    (void)self;
    (void)sysexData;
    (void)size;
}

static struct sig_MidiParser_Callbacks noOpCallbacks = {
    sig_MidiParser_noOpMessageCallback,
    sig_MidiParser_noOpSysexCallback,
    sig_MidiParser_noOpSysexEndCallback
};

static bool hasNullCallbacks(const struct sig_MidiParser_Callbacks* callbacks) {
    return callbacks->onMessage == NULL || callbacks->onSysexChunk == NULL ||
        callbacks->onSysexEnd == NULL;
}

enum sig_MidiParser_Status sig_MidiParser_init(struct sig_MidiParser* self,
    uint8_t* sysexBuffer, size_t sysexBufferSize,
    struct sig_MidiParser_Callbacks* callbacks) {
    if (sysexBuffer == NULL) {
        return sig_MidiParser_Status_NULL_BUFFER;
    }

    if (sysexBufferSize < 1) {
        return sig_MidiParser_Status_BUFFER_TOO_SMALL;
    }

    if (callbacks != NULL && hasNullCallbacks(callbacks)) {
        return sig_MidiParser_Status_NULL_CALLBACK;
    }

    self->sysexBuffer = sysexBuffer;
    self->sysexBufferSize = sysexBufferSize;

    self->callbacks = callbacks != NULL ? callbacks : &noOpCallbacks;

    self->isParsingSysex = false;
    self->sysexWriteIdx = 0;
    sig_MidiParser_reset(self);

    return sig_MidiParser_Status_SUCCESS;
}

extern inline void sig_MidiParser_startSysexMessage(
    struct sig_MidiParser* self,
    uint8_t byte) {
    self->isParsingSysex = true;
    self->runningStatusByte = 0;
    self->msgLen = 0;
    self->sysexWriteIdx = 0;
    sig_MidiParser_handleSysexByte(self, byte);
}

extern inline void sig_MidiParser_endSysexMessage(
    struct sig_MidiParser* self) {
    size_t size = self->sysexWriteIdx;
    self->isParsingSysex = false;
    self->sysexWriteIdx = 0;
    self->callbacks->onSysexEnd(self->callbacks, self->sysexBuffer, size);
}

extern inline void sig_MidiParser_handleSysexByte(
    struct sig_MidiParser* self, uint8_t byte) {
    self->sysexBuffer[self->sysexWriteIdx] = byte;
    self->sysexWriteIdx++;

    if (byte == sig_MIDI_STATUS_SYSEX_END) {
        sig_MidiParser_endSysexMessage(self);
    } else if (self->sysexWriteIdx == self->sysexBufferSize) {
        self->sysexWriteIdx = 0;
        self->callbacks->onSysexChunk(self->callbacks, self->sysexBuffer,
            self->sysexBufferSize);
    }
}

extern inline void sig_MidiParser_handleNonRealtimeStatusByte(
    struct sig_MidiParser* self, uint8_t byte) {
    // System common messages (0xF1-0xF7) cancel running status.
    // Channel messages (0x80-0xEF) set it.
    self->runningStatusByte = (byte < 0xF0) ? byte : 0;
    self->message[0] = byte;
    self->expectedDataBytes = sig_MidiParser_messageDataSize(byte);

    if (self->expectedDataBytes > 0) {
        self->msgLen = 1;
        return;
    }

    self->msgLen = 0;

    // Tune Request is the only system common message without data bytes. 0xF4 and 0xF5 are undefined, and an End of Exclusive outside SysEx has nothing to end, so they all only clear running status.
    if (byte == sig_MIDI_STATUS_TUNE_REQUEST) {
        self->callbacks->onMessage(self->callbacks, self->message, 1);
    }
}

extern inline void sig_MidiParser_handleRealtimeByte(
    struct sig_MidiParser* self, uint8_t byte) {
    // The parser ignores these because they're undefined in MIDI 1.0.
    if (byte == 0xF9 || byte == 0xFD) {
        return;
    }

    // In MIDI 1.0, a receiver that receives System Reset should clear running status.
    if (byte == sig_MIDI_STATUS_SYSTEM_RESET) {
        self->runningStatusByte = 0;
        self->msgLen = 0;
    }

    self->realtimeByte = byte;
    self->callbacks->onMessage(self->callbacks, &self->realtimeByte, 1);
}

extern inline void sig_MidiParser_handleDataByte(
    struct sig_MidiParser* self, uint8_t byte) {
    if (self->msgLen == 0) {
        // No running status. We're in the midst of a message that we
        // missed the start of. Ignore this byte.
        if (self->runningStatusByte == 0) {
            return;
        }

        // Set up for running status.
        self->message[0] = self->runningStatusByte;
        self->msgLen = 1;
    }

    // Add data byte
    self->message[self->msgLen] = byte;
    self->msgLen++;

    if (self->msgLen > self->expectedDataBytes) {
        uint32_t size = self->msgLen;
        self->msgLen = 0;
        self->callbacks->onMessage(self->callbacks, self->message, size);
    }
}

extern inline void sig_MidiParser_feedByte(struct sig_MidiParser* self,
    uint8_t byte) {
    // Real-time messages (0xF8-0xFF) can occur at any time,
    // and are only single byte messages, so can be dispatched immediately.
    if (byte >= 0xF8) {
        sig_MidiParser_handleRealtimeByte(self, byte);
        return;
    }

    // We're already in the midst of receiving a SysEx message.
    if (self->isParsingSysex) {
        if (byte < 0x80 || byte == sig_MIDI_STATUS_SYSEX_END) {
            sig_MidiParser_handleSysexByte(self, byte);
        } else {
            // A non-realtime status byte ends the current SysEx transfer.
            sig_MidiParser_endSysexMessage(self);
            sig_MidiParser_feedByte(self, byte);
        }

        return;
    }

    // Start of new SysEx message.
    if (byte == 0xF0) {
        sig_MidiParser_startSysexMessage(self, byte);
        return;
    }

    // Status byte for any non-realtime message.
    if (byte & 0x80) {
        sig_MidiParser_handleNonRealtimeStatusByte(self, byte);
        return;
    }

    // This is a data byte
    sig_MidiParser_handleDataByte(self, byte);
}

void sig_MidiParser_feedBytes(struct sig_MidiParser* self,
    const uint8_t* buffer, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        sig_MidiParser_feedByte(self, buffer[i]);
    }
}
