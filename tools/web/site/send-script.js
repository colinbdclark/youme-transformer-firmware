// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

import { COMMAND_NAMES, ScriptUpload, Status } from "./youme-protocol.js";

// Milliseconds.
const REPLY_TIMEOUT = 5000;

function withTimeout(promise, timeout, message) {
    return new Promise((resolve, reject) => {
        const timer = setTimeout(() => reject(new Error(message)), timeout);
        promise.then((value) => {
            clearTimeout(timer);
            resolve(value);
        }, (error) => {
            clearTimeout(timer);
            reject(error);
        });
    });
}

function waitForStatus(input, upload, timeout) {
    return new Promise((resolve, reject) => {
        const listen = (event) => {
            const status = upload.statusOf(event.data);
            if (status !== null) {
                stopWaiting();
                resolve(status);
            }
        };
        const timer = setTimeout(() => {
            stopWaiting();
            reject(new Error(`The board didn't reply to the ${COMMAND_NAMES[upload.lastCommand]} request.`));
        }, timeout);
        const stopWaiting = () => {
            clearTimeout(timer);
            input.removeEventListener("midimessage", listen);
        };
        input.addEventListener("midimessage", listen);
    });
}

export async function sendScript(source, output, input, onReply,
    timeout = REPLY_TIMEOUT) {
    await withTimeout(input.open(), timeout, "The board's MIDI input didn't open.");
    const upload = new ScriptUpload(source);
    for (let request = upload.nextRequest(); request; request = upload.nextRequest()) {
        const reply = waitForStatus(input, upload, timeout);
        output.send(request);
        const status = await reply;
        onReply(upload.lastCommand, status);
        if (status !== Status.SUCCESS) {
            return false;
        }
    }

    return true;
}
