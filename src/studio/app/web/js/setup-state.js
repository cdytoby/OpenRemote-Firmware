/* The board and files chosen for an installation. The Setup and Dock tabs share
   them, as there is only ever one board plugged in, so both draw every change. */
import { getJson, postJson } from './api.js';
import { byId } from './dom.js';

export const setup = {
  busy: false,
  selection: { boardDetected: false, detectedPort: '', detectedDevice: '', firmware: null, webConfig: null, sensorTest: null },
};

const renderers = [];

export function onSetupChange(render) {
  renderers.push(render);
}

export function renderSetup() {
  renderers.forEach(render => render());
}

export function setSetupBusy(busy) {
  setup.busy = busy;
  document.querySelectorAll('.setupAction,#setupRefresh').forEach(control => { control.disabled = busy; });
  byId('setupPort').disabled = busy;
  if (!busy) renderSetup();
}

export async function loadSetupSelection() {
  keepSelection(await getJson('/setup/info'));
  renderSetup();
}

/* Sends a request that can change the selection, and returns the answer. */
export async function postSetup(path, payload) {
  setSetupBusy(true);
  const answer = await postJson(path, payload);
  keepSelection(answer);
  setSetupBusy(false);
  return answer;
}

function keepSelection(answer) {
  if (answer.selection) setup.selection = answer.selection;
}
