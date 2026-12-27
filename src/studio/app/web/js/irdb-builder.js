import { getJson, postJson } from './api.js';
import { byId, onClick } from './dom.js';
import { reloadBrowser } from './irdb-browser.js';

const POLL_MS = 500;

let choosingFolder = false;
/* The server's "done" stays true after a build until the next one starts, so
   act on it once. Reloading on every poll made the IRDB Browser's count flip
   between the search's matches and the whole database twice a second. */
let wasDone = true;

export function initBuilder() {
  onClick('buildBtn', startBuild);
  pollBuild();
}

async function startBuild() {
  choosingFolder = true;
  byId('buildBtn').disabled = true;
  const sources = [...document.querySelectorAll('.src:checked')].map(box => box.value);
  const answer = await postJson('/start-build', { sources });
  choosingFolder = false;
  if (answer.error) alert(answer.error);
}

async function pollBuild() {
  const state = await getJson('/status');
  if ('running' in state) renderBuild(state);
  setTimeout(pollBuild, POLL_MS);
}

function renderBuild(state) {
  const log = byId('buildLog');
  log.value = state.log.join('\n');
  log.scrollTop = log.scrollHeight;
  byId('buildBar').style.width = state.progress + '%';
  byId('buildPercent').textContent = state.progress;
  byId('buildDownloadedMb').textContent = state.downloaded_mb.toFixed(1);
  byId('buildStatus').textContent = state.current;
  byId('buildRecords').textContent = state.records;
  byId('buildSizeMb').textContent = state.bin_mb.toFixed(1);
  byId('buildBtn').disabled = choosingFolder || state.running;
  if (state.done && !wasDone) reloadBrowser();
  wasDone = state.done;
}
