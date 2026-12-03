// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

var semitones = 12;

function onMIDI(event) {
    var data = event.data;
    var output = midiOutputs[event.input];
    if (!isNoteMessage(data)) {
        output.send(data);
        return;
    }

    var note = data[1] + semitones;
    if (note >= 0 && note <= 127) {
        output.send([data[0], note, data[2]]);
    }
}

function isNoteMessage(data) {
    var type = data[0] & 0xF0;
    return type === 0x80 || type === 0x90 || type === 0xA0;
}
