// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

import { COMMAND_NAMES, Status } from "./youme-protocol.js";
import { sendScript } from "./send-script.js";

const BOARD_NAME = "YouMe Transformer";

const STATUS_DESCRIPTIONS = Object.freeze({
    [Status.SUCCESS]: "success",
    [Status.UNSUPPORTED]: "unsupported version, command, or payload",
    [Status.OUT_OF_ORDER]: "request out of order",
    [Status.TOO_LARGE]: "script too large",
    [Status.CHECKSUM_MISMATCH]: "checksum mismatch",
    [Status.LOAD_FAILED]: "script failed to load",
    [Status.WRITE_FAILED]: "flash write failed"
});

const page = {
    unsupported: document.getElementById("unsupported"),
    connect: document.getElementById("connect"),
    board: document.getElementById("board"),
    form: document.getElementById("send-form"),
    script: document.getElementById("script"),
    send: document.getElementById("send"),
    clear: document.getElementById("clear"),
    log: document.getElementById("log")
};

let access = null;
let isSending = false;

function log(text) {
    const item = document.createElement("li");
    item.textContent = text;
    page.log.append(item);
}

function boardOutputs() {
    return [...access.outputs.values()].filter((output) => output.name.includes(BOARD_NAME));
}

function updateControls() {
    const hasBoard = page.board.options.length > 0;
    page.board.disabled = !hasBoard || isSending;
    page.send.disabled = !hasBoard || isSending;
    page.clear.disabled = !hasBoard || isSending;
}

function showBoards() {
    const options = boardOutputs().map((output) => new Option(output.name, output.id));
    page.board.replaceChildren(...options);
    updateControls();
}

async function connect() {
    try {
        access = await navigator.requestMIDIAccess({sysex: true});
    } catch (error) {
        log(`Couldn't access MIDI: ${error.message}`);
        return;
    }

    access.addEventListener("statechange", showBoards);
    showBoards();
    log(boardOutputs().length > 0 ? "Connected." : `No ${BOARD_NAME} is connected.`);
}

function selectedPorts() {
    const output = access.outputs.get(page.board.value);
    const input = [...access.inputs.values()].find((candidate) => candidate.name === output.name);
    return {output, input};
}

function describe(command, status) {
    return `${COMMAND_NAMES[command]}: ${STATUS_DESCRIPTIONS[status] ?? "unknown status"}`;
}

async function upload(source, start, success) {
    const {output, input} = selectedPorts();
    if (!input) {
        log(`Couldn't find the MIDI input for ${output.name}.`);
        return;
    }

    isSending = true;
    updateControls();
    log(start);
    try {
        const succeeded = await sendScript(source, output, input,
            (command, status) => log(describe(command, status)));
        if (succeeded) {
            log(success);
        }
    } catch (error) {
        log(error.message);
    } finally {
        isSending = false;
        updateControls();
    }
}

async function sendSelectedScript(event) {
    event.preventDefault();
    const file = page.script.files[0];
    const source = new Uint8Array(await file.arrayBuffer());
    await upload(source, `Sending ${file.name}, ${source.length} bytes.`,
        `${file.name} is stored and running.`);
}

function clearStoredScript() {
    return upload(new Uint8Array(), "Clearing the stored script.",
        "The stored script is cleared, and the built-in script is running.");
}

if (navigator.requestMIDIAccess) {
    page.connect.addEventListener("click", connect);
    page.form.addEventListener("submit", sendSelectedScript);
    page.clear.addEventListener("click", clearStoredScript);
} else {
    page.unsupported.hidden = false;
    page.connect.disabled = true;
}
