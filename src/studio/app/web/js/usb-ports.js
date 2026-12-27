import { getJson } from './api.js';
import { byId, escapeHtml } from './dom.js';

export async function loadPorts(selectId) {
  const select = byId(selectId);
  const previous = select.value;
  select.innerHTML = '<option value="">Scanning for USB boards…</option>';
  const ports = (await getJson('/usb-ports')).ports || [];
  select.innerHTML = ports.length
    ? ports.map(port => `<option value="${escapeHtml(port)}">${escapeHtml(port)}</option>`).join('')
    : '<option value="">No USB serial ports found</option>';
  if (ports.includes(previous)) select.value = previous;
}
