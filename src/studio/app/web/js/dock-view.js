/* Set Up a New Dock. Shares the server's detection and file selection with the
   remote tab, but keeps its own controls, so nothing here asks for a WebConfig
   or an SD card the dock does not have. */
import { byId, escapeHtml, onClick } from './dom.js';
import { setViewMessage } from './job-progress.js';
import { runJob } from './setup-job.js';
import { loadSetupSelection, onSetupChange, postSetup, setup } from './setup-state.js';
import { loadPorts } from './usb-ports.js';
import { requirePort, viewPort } from './view-port.js';

export function initDockView() {
  onSetupChange(renderSelection);
  onClick('dockRefresh', openDockView);
  byId('dockPort').addEventListener('change', renderSelection);
  onClick('dockDetect', detectBoard);
  onClick('dockChooseFirmware', chooseFirmware);
  onClick('dockInstall', installDock);
}

export async function openDockView() {
  if (setup.busy) return;
  await loadPorts('dockPort');
  loadSetupSelection();
}

function renderSelection() {
  const { firmware, boardDetected, detectedPort, detectedDevice } = setup.selection;
  const boardReady = boardDetected && detectedPort === viewPort('dock');
  const isDock = boardReady && detectedDevice === 'dock';
  const isDockFirmware = firmware?.device === 'dock';
  const readyToInstall = !setup.busy && isDock && isDockFirmware;
  byId('dockChoices').hidden = !isDock;
  byId('dockFirmwareChoice').innerHTML = firmware
    ? `<strong>${isDockFirmware ? 'Dock firmware' : 'NOT dock firmware'} ${escapeHtml(firmware.version)}</strong>${escapeHtml(firmware.name)}`
    : 'No dock firmware selected - choose the complete image, its name ends in factory.bin';
  byId('dockInstall').disabled = !readyToInstall;
  /* The step carries .locked, which is opacity .42 on everything inside it -
     the button included. Enabling the button without clearing that left it
     genuinely clickable but looking disabled, which is worse than either. */
  byId('dockStep2').classList.toggle('locked', !readyToInstall);
  const blocker = installBlocker(boardReady, isDock, isDockFirmware);
  byId('dockFirmwareText').textContent = blocker
    ? `Still to do: ${blocker}.`
    : 'Writes the firmware to the dock and restarts it.';
}

function installBlocker(boardReady, isDock, isDockFirmware) {
  if (!boardReady) return 'detect the board';
  if (!isDock) return 'plug in a dock - the board found is an OpenRemote remote (ESP32-S3)';
  if (!setup.selection.firmware) return 'choose a complete dock .bin';
  if (!isDockFirmware) return 'choose DOCK firmware - the selected file is for the remote';
  return '';
}

async function detectBoard() {
  const port = requirePort('dock');
  if (!port) return;
  setViewMessage('dock', 'Checking the USB board…');
  const answer = await postSetup('/setup/detect', { port });
  if (answer.error) setViewMessage('dock', answer.error, 'err');
  else if (setup.selection.detectedDevice === 'dock') setViewMessage('dock', 'ESP32-C3 detected. Choose the dock firmware.', 'ok');
  else setViewMessage('dock', 'That is an OpenRemote remote (ESP32-S3), not a dock. Use Setup New Remote for it.', 'err');
}

async function chooseFirmware() {
  setViewMessage('dock', 'Choose a dock firmware .bin file…');
  const answer = await postSetup('/setup/choose-firmware');
  const { firmware } = setup.selection;
  if (answer.error) setViewMessage('dock', answer.error, 'err');
  else if (answer.cancelled) setViewMessage('dock', 'Firmware selection cancelled.');
  else if (firmware.device !== 'dock') setViewMessage('dock', `That is remote firmware (${firmware.chip}). Choose a dock .bin built for the ESP32-C3.`, 'err');
  else setViewMessage('dock', `Dock firmware ${firmware.version} selected.`, 'ok');
}

function installDock() {
  const port = requirePort('dock');
  if (!port) return;
  if (!confirm(`Install OpenRemote Dock firmware ${setup.selection.firmware.version}?\n\nThis writes the bootloader, partition table and firmware, setting the dock up from scratch. Any existing pairing is erased.\n\nOnly remotes with the original OpenRemote firmware can use a dock.`)) return;
  runJob({
    view: 'dock', path: '/setup/flash', payload: { port },
    status: 'Installing dock firmware…', failureTitle: 'Install could not start',
  });
}
