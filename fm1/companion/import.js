import createDecoder from './decode.mjs';
import { Companion, findCompanions } from '../companion/companion.js';

const byId = id => document.getElementById(id);
const file = byId('file'), bankName = byId('name'), preview = byId('preview');
const status = byId('status'), send = byId('send'), connect = byId('connect'), devices = byId('devices');
const maxBytes = 256 * 1024;
const decoder = createDecoder();
let payload, client, busy;

function refresh() {
    send.disabled = !payload || !client || busy;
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
    payload = undefined;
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
        const length = wasm._decode_bank(bytes.length);
        if (length < 0)
            throw Error({[-1]:'No supported Roland tones were found.', [-2]:'The SysEx file is malformed.',
                         [-3]:'This bank has more than 64 tones.'}[length]);
        payload = wasm.HEAPU8.slice(wasm._bank_output(), wasm._bank_output() + length);
        bankName.value = chosen.name.replace(/\.syx$/i, '').slice(0, 24);
        preview.textContent = payload[29] + ' patches ready to import. Existing banks are kept.';
        status.textContent = '';
        send.textContent = 'Import ' + payload[29] + ' patches';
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
    if (!client || !payload || busy)
        return;
    busy = true;
    refresh();
    try {
        const name = bankName.value.trim().replace(/[^ -~]/g, '-');
        if (!name)
            throw Error('Enter a bank name.');
        payload.fill(0, 4, 29);
        payload.set(new TextEncoder().encode(name), 4);
        const banks = (await client.files()).filter(f => /^bank[1-4]$/.test(f.name));
        for (const bank of banks.filter(f => f.size === payload.length)) {
            const existing = await client.read(bank.index);
            if (existing.subarray(29).every((byte, i) => byte === payload[i + 29])) {
                status.textContent = 'This bank is already on the FM-1.';
                return;
            }
        }
        const destination = banks.find(f => f.size === 0 && f.room >= payload.length);
        if (!destination)
            throw Error(banks.length ? 'All four bank slots are full.' : 'Install a build with preset import support first.');
        status.textContent = 'Sending bank…';
        await client.write(destination.index, payload);
        status.textContent = name + ' added. The current sound is still loaded.';
    } catch (error) {
        status.textContent = error.message;
    } finally {
        busy = false;
        refresh();
    }
});
