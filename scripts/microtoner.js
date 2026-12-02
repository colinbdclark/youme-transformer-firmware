// Copyright 2024 Tony Atkins
// SPDX-License-Identifier: BSD-3-Clause
// A JavaScript implementation of Pico Microtoner
// https://github.com/duhrer/pico-microtoner

var tuning;
var soundingKey = null;

configure({
    notesPerOctave: 5,
    // Semitones.
    pitchBendRange: 2,
    centralInputNote: 60,
    centralOutputNote: 60,
    multitimbral: false
});

function configure(settings) {
    checkTuning(settings);
    tuning = settings;
}

function checkTuning(settings) {
    if (!isPositiveInteger(settings.notesPerOctave)) {
        throw new Error("notesPerOctave must be a positive integer.");
    }

    if (settings.pitchBendRange < 1) {
        throw new Error("pitchBendRange must be at least 1 semitone.");
    }

    var numChannels = numChannelsFor(settings.notesPerOctave);
    if (settings.multitimbral && numChannels > 16) {
        throw new Error("Multitimbral mode needs " +
            numChannels +
            " channels for " + settings.notesPerOctave +
            " notes per octave, but MIDI has 16.");
    }
}

function isPositiveInteger(value) {
    return value >= 1 && Math.floor(value) === value;
}

function onMIDI(event) {
    var type = event.data[0] & 0xF0;
    if (type !== 0x80 && type !== 0x90 && type !== 0xA0) {
        return;
    }

    var key = event.data[1];
    var velocity = event.data[2];
    var pitch = retune(key);
    if (pitch.note < 0 || pitch.note > 127) {
        return;
    }

    if (tuning.multitimbral) {
        playMultitimbral(type, pitch, velocity);
    } else {
        playMonotimbral(type, key, pitch, velocity);
    }
}

function isNoteOn(type, velocity) {
    return type === 0x90 && velocity > 0;
}

function isNoteOff(type, velocity) {
    return type === 0x80 || (type === 0x90 && velocity === 0);
}

function playMultitimbral(type, pitch, velocity) {
    if (isNoteOn(type, velocity)) {
        tuneChannels();
    }
    send([type | pitch.channel, pitch.note, velocity]);
}

function tuneChannels() {
    var step = gcd(12, tuning.notesPerOctave);
    var numChannels = numChannelsFor(tuning.notesPerOctave);
    for (var channel = 1; channel < 16; channel++) {
        var detune = channel < numChannels ? channel * step : 0;
        sendPitchBend(channel, bendFor(detune));
    }
}

function playMonotimbral(type, key, pitch, velocity) {
    if (isNoteOn(type, velocity)) {
        startNote(key, pitch, velocity);
    } else if (key === soundingKey) {
        send([type, pitch.note, velocity]);
        if (isNoteOff(type, velocity)) {
            soundingKey = null;
        }
    }
}

function startNote(key, pitch, velocity) {
    if (soundingKey !== null) {
        send([0x80, retune(soundingKey).note, 0]);
    }
    sendPitchBend(0, pitch.bend);
    send([0x90, pitch.note, velocity]);
    soundingKey = key;
}

function retune(key) {
    var steps = key - tuning.centralInputNote;
    var semitones = Math.floor(steps * 12 / tuning.notesPerOctave);
    // 1/notesPerOctave semitones.
    var detune = steps * 12 - semitones * tuning.notesPerOctave;
    return {
        note: tuning.centralOutputNote + semitones,
        channel: tuning.multitimbral ?
            detune / gcd(12, tuning.notesPerOctave) : 0,
        bend: bendFor(detune)
    };
}

function bendFor(detune) {
    return 8192 + Math.round(detune * 8192 /
        (tuning.notesPerOctave * tuning.pitchBendRange));
}

function numChannelsFor(notesPerOctave) {
    return notesPerOctave / gcd(12, notesPerOctave);
}

function gcd(a, b) {
    while (b !== 0) {
        var rest = a % b;
        a = b;
        b = rest;
    }
    return a;
}

function sendPitchBend(channel, bend) {
    send([0xE0 | channel, bend & 0x7F, bend >> 7]);
}

function send(message) {
    midiOutputs.usbDevice.send(message);
}
