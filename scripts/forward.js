// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

var routes = {
    trs: [midiOutputs.trs, midiOutputs.usbDevice, midiOutputs.usbHost],
    usbDevice: [midiOutputs.trs, midiOutputs.usbHost],
    usbHost: [midiOutputs.trs, midiOutputs.usbDevice]
};

function onMIDI(event) {
    var outputs = routes[event.input];
    for (var i = 0; i < outputs.length; i++) {
        outputs[i].send(event.data);
    }
}
