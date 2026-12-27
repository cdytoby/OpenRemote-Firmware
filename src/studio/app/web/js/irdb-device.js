/* The device details in the IRDB Browser, and sending that device to the remote. */
import { getJson, postJson } from './api.js';
import { byId, escapeHtml, onClick } from './dom.js';
import { tagList } from './tag-list.js';
import { loadPorts } from './usb-ports.js';

const REMOTE_MAX_COMMANDS = 200;
const SHOWN_COMMANDS = 80;

export async function showDevice(id) {
  const device = await getJson('/device?id=' + encodeURIComponent(id));
  if (device.error) return;
  const limitNote = device.buttons.length > REMOTE_MAX_COMMANDS
    ? '<div class="detailKV">The remote holds 200 commands per device, so only the first 200 will be sent.</div>' : '';
  const commands = device.ir.slice(0, SHOWN_COMMANDS).map(commandCard).join('')
    || '<p class="detailKV">No command details stored for this source.</p>';
  byId('details').innerHTML = `<div class="detailTitle">${escapeHtml(device.brand)} ${escapeHtml(device.model)}</div><div class="detailKV">${escapeHtml(device.category)} • ${escapeHtml(device.source)} • ${escapeHtml(device.format)}</div>${limitNote}<div>${tagList(device.protocols)}</div>
    <div class="usbPanel"><b>Send to OpenRemote over USB</b><div class="detailKV">Choose the remote's USB serial port and close Arduino Serial Monitor before sending this selected IR device.</div><div class="usbRow"><select id="usbPortSelect"></select><button class="secondary" id="usbRefresh">Refresh</button><button class="primary" id="usbSend">Send</button></div><div class="usbStatus" id="usbStatus">Ready.</div></div>
    <h3>Available buttons (${device.buttons.length})</h3><div>${tagList(device.buttons)}</div><h3>IR command preview</h3>${commands}`;
  onClick('usbRefresh', loadDevicePorts);
  onClick('usbSend', () => sendDevice(id));
  loadDevicePorts();
}

function loadDevicePorts() {
  loadPorts('usbPortSelect');
}

function commandCard(command) {
  const details = ['Protocol', 'Address', 'Command', 'Code']
    .filter(label => command[label.toLowerCase()])
    .map(label => `${label}: ${escapeHtml(command[label.toLowerCase()])}`);
  return `<div class="result"><b>${escapeHtml(command.name || 'Command')}</b><div class="detailKV">${details.join(' ')}</div></div>`;
}

async function sendDevice(id) {
  const port = byId('usbPortSelect').value;
  if (!port) {
    showStatus('Choose a USB serial port first.', 'err');
    return;
  }
  showStatus('Sending selected IR device over USB…');
  const answer = await postJson('/usb/import-device', { id, port });
  if (answer.error) {
    showStatus(answer.error, 'err');
    return;
  }
  const count = answer.deviceFileCount === undefined ? '' : ` Remote now has ${answer.deviceFileCount} .ir device file(s).`;
  showStatus(`Sent ${answer.device} with ${answer.commands} command(s). The remote saved ${answer.filename} to ${answer.path || '/devices'}.${count}`, 'ok');
}

function showStatus(message, type = '') {
  const status = byId('usbStatus');
  status.className = ('usbStatus ' + type).trim();
  status.textContent = message;
}
