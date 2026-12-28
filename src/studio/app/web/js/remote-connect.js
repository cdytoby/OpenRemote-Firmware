import { byId, escapeHtml, onClick } from './dom.js';

const STORAGE_KEY = 'openremoteRecent';
const MAX_RECENT = 3;

export function initRemoteConnect() {
  onClick('connectBtn', connectToEnteredAddress);
  byId('recentList').addEventListener('click', event => {
    const entry = event.target.closest('.recent');
    if (!entry) return;
    if (event.target.closest('.removeRecent')) removeRecent(entry.dataset.address);
    else connect(entry.dataset.address);
  });
  renderRecent();
}

function connectToEnteredAddress() {
  const address = byId('remoteIp').value.trim().replace(/^https?:\/\//, '').replace(/\/.*$/, '');
  if (address) connect(address);
  else alert('Enter an IP address first');
}

function connect(address) {
  byId('remoteIp').value = address;
  saveRecent([address, ...withoutAddress(address)]);
  window.open('http://' + address, '_blank');
}

function removeRecent(address) {
  saveRecent(withoutAddress(address));
}

function withoutAddress(address) {
  return readRecent().filter(entry => entry !== address);
}

function readRecent() {
  try {
    return JSON.parse(localStorage.getItem(STORAGE_KEY) || '[]');
  } catch {
    return [];
  }
}

function saveRecent(addresses) {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(addresses.slice(0, MAX_RECENT)));
  renderRecent();
}

function renderRecent() {
  const entries = readRecent().map(address => {
    const text = escapeHtml(address);
    return `<div class="recent" data-address="${text}"><div><b>${text}</b><small>OpenRemote device</small></div><button class="removeRecent">×</button></div>`;
  });
  byId('recentList').innerHTML = entries.join('') || '<p style="color:var(--muted)">No recent connections yet.</p>';
}
