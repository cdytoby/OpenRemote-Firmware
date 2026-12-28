import { BACKUP_WARNING, backUpRemote } from './backup.js';
import { byId, escapeHtml, onClick } from './dom.js';
import { setViewMessage } from './job-progress.js';
import { onJobFinished, runJob } from './setup-job.js';
import { loadSetupSelection, onSetupChange, postSetup, renderSetup, setup } from './setup-state.js';
import { loadPorts } from './usb-ports.js';
import { requirePort, viewPort } from './view-port.js';

/* How long a board that was just flashed takes to show its USB port again. */
const RESTART_MS = 1200;

export function initSetupView() {
  onSetupChange(renderSelection);
  onClick('setupRefresh', loadSetupPorts);
  byId('setupPort').addEventListener('change', renderSelection);
  onClick('setupDetect', detectBoard);
  onClick('setupChooseFirmware', chooseFirmware);
  onClick('setupChooseWebConfig', chooseWebConfig);
  onClick('setupSensorInstall', installSensorTest);
  byId('setupFormatCard').addEventListener('change', renderSelection);
  onClick('setupInstall', installRemote);
  onJobFinished(state => {
    if (state.done && ['flash', 'sensor'].includes(state.operation)) setTimeout(loadSetupPorts, RESTART_MS);
  });
}

export function openSetupView() {
  loadSetupPorts();
  loadSetupSelection();
}

async function loadSetupPorts() {
  if (setup.busy) return;
  await loadPorts('setupPort');
  renderSetup();
}

function renderSelection() {
  const { firmware, webConfig, boardDetected, detectedPort } = setup.selection;
  const boardReady = boardDetected && detectedPort === viewPort('setup');
  const readyToInstall = boardReady && firmware && (webConfig || !needsWebConfig());
  byId('setupChoices').hidden = !boardReady;
  byId('setupFirmwareChoice').innerHTML = firmware
    ? `<strong>Firmware ${escapeHtml(firmware.version)}</strong>${escapeHtml(firmware.name)}`
    : 'No firmware selected - choose OpenRemote_&lt;version&gt;.bin';
  byId('setupWebConfigChoice').innerHTML = webConfig
    ? `<strong>WebConfig ${escapeHtml(webConfig.version)}</strong>${escapeHtml(webConfig.name)}`
    : 'No WebConfig selected';
  byId('setupInstall').disabled = setup.busy || !readyToInstall;
  byId('setupSensorInstall').disabled = setup.busy || !boardReady;
  byId('setupStep2').classList.toggle('locked', !readyToInstall);
  const blockers = installBlockers(boardReady);
  byId('setupFirmwareText').textContent = blockers.length
    ? `Waiting on: ${blockers.join(', ')}.`
    : `Installs firmware ${firmware.version}, waits for the remote to restart, then prepares its SD card with ${webConfig ? `WebConfig ${webConfig.version}, ` : ''}Default icons and themes.${webConfig ? '' : ' The WebConfig on the card is kept.'}`;
}

/* Formatting erases the WebConfig on the card. */
function needsWebConfig() {
  return byId('setupFormatCard').checked;
}

function installBlockers(boardReady) {
  const { firmware, webConfig, detectedDevice } = setup.selection;
  const blockers = [];
  if (!boardReady) blockers.push('detect the board');
  if (!firmware) blockers.push('choose a firmware .bin');
  /* Named explicitly: picking the remote .bin with a dock plugged in is the
     likeliest mistake, and the install would refuse it anyway. */
  if (firmware && detectedDevice && firmware.device !== detectedDevice) {
    blockers.push(`choose ${detectedDevice} firmware - the selected file is for the ${firmware.device}`);
  }
  if (!webConfig && needsWebConfig()) blockers.push('choose a WebConfig .html, as formatting erases the one on the SD card');
  if (!viewPort('setup')) blockers.push('select the USB port');
  return blockers;
}

async function detectBoard() {
  const port = requirePort('setup');
  if (!port) return;
  setViewMessage('setup', 'Checking the USB board…');
  const answer = await postSetup('/setup/detect', { port });
  if (answer.error) setViewMessage('setup', answer.error, 'err');
  else setViewMessage('setup', 'ESP32-S3 detected. Choose the firmware file, and WebConfig for a new remote.', 'ok');
}

async function chooseFirmware() {
  setViewMessage('setup', 'Choose an OpenRemote firmware .bin file…');
  const answer = await postSetup('/setup/choose-firmware');
  if (answer.error) setViewMessage('setup', answer.error, 'err');
  else if (answer.cancelled) setViewMessage('setup', 'Firmware selection cancelled.');
  else setViewMessage('setup', `Firmware ${setup.selection.firmware.version} selected.`, 'ok');
}

async function chooseWebConfig() {
  setViewMessage('setup', 'Choose an OpenRemote WebConfig .html file…');
  const answer = await postSetup('/setup/choose-webconfig');
  if (answer.error) setViewMessage('setup', answer.error, 'err');
  else if (answer.cancelled) setViewMessage('setup', 'WebConfig selection cancelled.');
  else setViewMessage('setup', `WebConfig ${setup.selection.webConfig.version} selected.`, 'ok');
}

async function installRemote() {
  const port = requirePort('setup');
  if (!port) return;
  const formatBox = byId('setupFormatCard');
  const backupBox = byId('setupBackupFirst');
  const formatCard = formatBox.checked;
  if (!confirm(installQuestion(formatCard, backupBox.checked))) return;
  if (backupBox.checked) {
    if (!await backUpRemote('setup')) return;
    backupBox.checked = false;
  }
  const state = await runJob({
    view: 'setup', path: '/setup/install-all', payload: { port, formatCard },
    status: 'Installing firmware…', failureTitle: 'Install could not start',
    failureHint: 'Press Install again to retry.',
  });
  if (state) {
    formatBox.checked = false;
    renderSetup();
  }
}

function installQuestion(formatCard, backupFirst) {
  const { firmware, webConfig } = setup.selection;
  const cardText = formatCard
    ? `Studio then FORMATS THE SD CARD. EVERYTHING on it is erased: settings, devices, activities, macros, custom icons and themes, the infrared database and all backups on the card. This cannot be undone. WebConfig ${webConfig.version}, Default icons and themes are installed on the empty card.`
    : `Studio then creates any missing folders on the SD card and installs ${webConfig ? `WebConfig ${webConfig.version}, ` : ''}Default icons and themes. ${webConfig ? '' : 'No WebConfig was chosen, so the one on the card is kept. A new remote needs one: cancel and choose it first. '}Settings, devices, activities and backups on the card are left alone, and the remote uses them again.`;
  const backupText = backupFirst ? `First, a backup of the remote is saved to this computer. ${BACKUP_WARNING}\n\n` : '';
  return `Install OpenRemote ${firmware.version} and prepare the SD card?\n\n${backupText}This writes the complete firmware image, which erases the data in the remote's internal flash. If it ran firmware before 7.1, Bluetooth pairings and battery history are lost.\n\n${cardText}\n\nLeave the SD card in the remote and close Arduino Serial Monitor.`;
}

async function installSensorTest() {
  const port = requirePort('setup');
  if (!port) return;
  setViewMessage('setup', 'Choose a Sensor Test .bin file…');
  const answer = await postSetup('/setup/choose-sensor');
  if (answer.error || answer.cancelled) {
    setViewMessage('setup', answer.error || 'Sensor Test selection cancelled.', answer.error ? 'err' : '');
    return;
  }
  const { name } = setup.selection.sensorTest;
  setViewMessage('setup', name + ' selected.');
  if (!confirm(`Install ${name} on this ESP32-S3? This temporarily replaces OpenRemote in internal flash. The SD card, with your settings, is not changed. If it ran firmware before 7.1, Bluetooth pairings and battery history are lost. To return to OpenRemote, install it here.`)) return;
  runJob({
    view: 'setup', path: '/setup/flash-sensor', payload: { port },
    status: 'Starting Sensor Test installation…', failureTitle: 'Sensor Test could not be installed',
  });
}
