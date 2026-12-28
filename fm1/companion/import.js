import createDecoder from './decode.mjs';
import { Companion, findCompanions } from '../companion/companion.js';

const byId = id => document.getElementById(id);
const file = byId('file'), bankName = byId('name'), preview = byId('preview');
const status = byId('status'), send = byId('send'), connect = byId('connect'), devices = byId('devices');
const maxBytes = 256 * 1024;
const decoder = createDecoder();
let payloads, client, busy;

function refresh() {
    send.disabled = !payloads || !client || busy;
    connect.disabled = Boolean(busy);
    file.disabled = bankName.disabled = Boolean(busy);
}
function select(device) {
    client?.close();
    client = new Companion(device.input, device.output);
    devices.hidden = true;
    status.textContent = 'Connected to ' + device.name;
    refresh();
}
file.addEventListener('change', async () => {
    const chosen = file.files[0];
    payloads = undefined;
    refresh();
    if (!chosen)
        return;
    try {
        if (chosen.size > maxBytes)
            throw Error('Choose a SysEx file under 256 KiB.');
        const wasm = await decoder;
        const bytes = new Uint8Array(await chosen.arrayBuffer());
        if (file.files[0] !== chosen)
            return;
        wasm.HEAPU8.set(bytes, wasm._bank_input());
        const count = wasm._decode_bank(bytes.length);
        if (count < 0)
            throw Error({[-1]:'No supported Roland tones were found.', [-2]:'The SysEx file is malformed.',
                         [-3]:'This file has more than 256 tones.'}[count]);
        const size = wasm._bank_size();
        payloads = Array.from({length:count}, (_, i) =>
            wasm.HEAPU8.slice(wasm._bank_output() + i * size, wasm._bank_output() + (i + 1) * size));
        const patches = payloads.reduce((sum, payload) => sum + payload[29], 0);
        bankName.value = chosen.name.replace(/\.syx$/i, '').slice(0, 24);
        preview.textContent = patches + ' patches ready to import' + (count > 1 ? ' as ' + count + ' banks' : '') + '. Existing banks are kept.';
        status.textContent = '';
        send.textContent = 'Import ' + patches + ' patches';
    } catch (error) {
        if (file.files[0] === chosen)
            preview.textContent = error.message;
    }
    refresh();
});
connect.addEventListener('click', async () => {
    busy = true;
    refresh();
    devices.hidden = true;
    try {
        const inputs = new Map(), outputs = new Map();
        let midiError;
        try {
            const midi = await navigator.requestMIDIAccess({sysex:true});
            for (const [id, port] of midi.inputs) inputs.set(id, port);
            for (const [id, port] of midi.outputs) outputs.set(id, port);
        } catch (error) {
            midiError = error;
        }
        const {emuAccess} = await import('../emu/parts/port_client.js');
        const emu = emuAccess();
        await new Promise(resolve => setTimeout(resolve, 300));
        for (const [id, port] of emu.inputs) inputs.set(id, port);
        for (const [id, port] of emu.outputs) outputs.set(id, port);
        const found = (await findCompanions({inputs, outputs})).filter(d => d.hello.name === 'ALPHA DCO');
        if (!found.length)
            throw Error(midiError ? 'Allow USB MIDI with SysEx in desktop Chrome or Edge, or open the browser player.' :
                                   'No Alpha DCO device found. Check the cable or start the browser player.');
        if (found.length === 1)
            select(found[0]);
        else {
            status.textContent = 'Choose the destination FM-1.';
            devices.replaceChildren(...found.map(device => {
                const button = document.createElement('button');
                button.textContent = device.name;
                button.addEventListener('click', () => select(device));
                return button;
            }));
            devices.hidden = false;
        }
    } catch (error) {
        status.textContent = error.message;
    } finally {
        busy = false;
        refresh();
    }
});
send.addEventListener('click', async () => {
    if (!client || !payloads || busy)
        return;
    busy = true;
    refresh();
    try {
        const name = bankName.value.trim().replace(/[^ -~]/g, '-');
        if (!name)
            throw Error('Enter a bank name.');
        payloads.forEach((payload, i) => {
            const suffix = payloads.length > 1 ? ' ' + (i + 1) : '';
            payload.fill(0, 4, 29);
            payload.set(new TextEncoder().encode(name.slice(0, 24 - suffix.length).trimEnd() + suffix), 4);
        });
        const banks = (await client.files()).filter(f => /^bank[1-4]$/.test(f.name));
        const stored = [];
        for (const bank of banks.filter(f => f.size === payloads[0].length))
            stored.push(await client.read(bank.index));
        // Skip parts that are already there, whatever they are called.
        const missing = payloads.filter(payload =>
            !stored.some(existing => existing.subarray(29).every((byte, i) => byte === payload[i + 29])));
        if (!missing.length) {
            status.textContent = payloads.length > 1 ? 'These banks are already on the FM-1.' : 'This bank is already on the FM-1.';
            return;
        }
        const free = banks.filter(f => f.size === 0 && f.room >= payloads[0].length);
        if (!banks.length)
            throw Error('Install a build with preset import support first.');
        if (free.length < missing.length)
            throw Error(free.length ? 'This file needs ' + missing.length + ' bank slots and ' + free.length + (free.length === 1 ? ' is' : ' are') + ' free.' :
                                      'All four bank slots are full.');
        for (const [i, payload] of missing.entries()) {
            status.textContent = missing.length > 1 ? 'Sending bank ' + (i + 1) + ' of ' + missing.length + '…' : 'Sending bank…';
            await client.write(free[i].index, payload);
        }
        status.textContent = name + ' added' + (missing.length > 1 ? ' as ' + missing.length + ' banks' : '') + '. The current sound is still loaded.';
    } catch (error) {
        status.textContent = error.message;
    } finally {
        busy = false;
        refresh();
    }
});
