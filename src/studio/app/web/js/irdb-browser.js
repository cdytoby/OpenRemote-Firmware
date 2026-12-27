import { getJson, postFile } from './api.js';
import { byId, escapeHtml, onClick } from './dom.js';
import { formatNumber } from './format.js';
import { showDevice } from './irdb-device.js';
import { tagList } from './tag-list.js';

const TYPING_PAUSE_MS = 120;
const SHOWN_BUTTONS = 24;
const SOURCE_NAMES = {
  'Lucaslhm-Flipper-IRDB': 'Flipper IRDB',
  'Flipper-Firmware-Official': 'Official Flipper Firmware IR',
  'probonopd-lirc-remotes': 'LIRC Remotes',
  'probonopd-irdb': 'probonopd/irdb',
};

let searchTimer = null;

export function initBrowser() {
  onClick('loadDbBtn', uploadDatabase);
  byId('searchBox').addEventListener('input', scheduleSearch);
  byId('searchDbSelect').addEventListener('change', scheduleSearch);
  byId('results').addEventListener('click', event => {
    const result = event.target.closest('.result');
    if (result) showDevice(result.dataset.id);
  });
  loadDatabaseInfo();
}

export function reloadBrowser() {
  loadDatabaseInfo();
  scheduleSearch();
}

async function uploadDatabase() {
  const file = byId('dbFile').files[0];
  if (!file) {
    alert('Choose an OpenRemote.irdb file first');
    return;
  }
  const answer = await postFile('/upload-db', file);
  if (answer.error) {
    alert(answer.error);
    return;
  }
  byId('searchBox').value = '';
  reloadBrowser();
}

async function loadDatabaseInfo() {
  const info = await getJson('/db-info');
  const loaded = !info.error;
  const created = (loaded && info.build_date_short) || '—';
  /* Shown in the sidebar and in the IRDB Browser. */
  for (const [line, name, date] of [['sideLoaded', 'sideDbName', 'sideDbDate'],
    ['browserStatusLine', 'browserDbName', 'browserDbDate']]) {
    byId(line).innerHTML = loaded
      ? '<span class="statusDot"></span>Database Loaded'
      : '<span class="statusDot redStatus"></span>No database loaded';
    byId(name).textContent = 'OpenRemote.irdb' + (loaded ? ` (${info.size_mb.toFixed(1)} MB)` : '');
    byId(date).textContent = 'Created: ' + created;
  }
  byId('dbInfo').textContent = loaded ? 'Loaded database: ' + info.path : info.error;
  byId('stats').classList.toggle('sourceStats', loaded);
  byId('stats').innerHTML = loaded ? sourceTable(info) + versionLine(info, created) : '';
}

function versionLine(info, created) {
  const hint = info.index_version && info.index_version < 3 ? ' • Built before Studio 2.87: rebuild it for firmware 5.86' : '';
  return `<div class="detailKV">Version ${escapeHtml(info.version || '—')} • Created ${escapeHtml(created)}${hint}</div>`;
}

/* One row per source the database was built from, then the whole database. */
function sourceTable(info) {
  const cells = counts => [counts.devices, counts.brands, counts.buttons]
    .map(count => `<td>${formatNumber(count)}</td>`).join('');
  const rows = info.sources
    .map(source => `<tr><td>${escapeHtml(SOURCE_NAMES[source.name] || source.name)}</td>${cells(source)}</tr>`).join('');
  return `<table class="sourceTable"><thead><tr><th>Database</th><th>Devices</th><th>Brands</th><th>Buttons</th></tr></thead><tbody>${rows}<tr class="total"><td>Total</td>${cells(info)}</tr></tbody></table>`;
}

function scheduleSearch() {
  clearTimeout(searchTimer);
  searchTimer = setTimeout(search, TYPING_PAUSE_MS);
}

async function search() {
  const query = byId('searchBox').value.trim();
  const database = byId('searchDbSelect').value;
  const data = await getJson(`/search?q=${encodeURIComponent(query)}&db=${encodeURIComponent(database)}`);
  if (data.error) {
    byId('results').innerHTML = `<p>${escapeHtml(data.error)}</p>`;
    byId('countLine').textContent = '';
    return;
  }
  byId('countLine').textContent = formatNumber(data.total) + (data.total === 1 ? ' device' : ' devices')
    + (query ? ` matching "${query}"` : '');
  byId('results').innerHTML = data.results.map(resultCard).join('') || '<p>No results.</p>';
}

function resultCard(device) {
  return `<div class="result" data-id="${escapeHtml(device.id)}"><div class="resultHead"><b>${escapeHtml(device.brand)} ${escapeHtml(device.model)}</b><small>${escapeHtml(device.category)} • ${escapeHtml(device.source)} • ${escapeHtml(device.format)}</small></div><div>${tagList(device.protocols)}</div><div>${tagList(device.buttons.slice(0, SHOWN_BUTTONS))}</div></div>`;
}
