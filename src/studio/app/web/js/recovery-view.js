import { getJson, postFile, postJson } from './api.js';
import { BACKUP_WARNING, backUpRemote, offerBackup } from './backup.js';
import { byId, onClick, onFileChosen } from './dom.js';
import { followTransfer, showTransfer } from './file-transfer.js';
import { setViewMessage } from './job-progress.js';
import { prepareSdCard } from './sd-card.js';
import { loadPorts } from './usb-ports.js';
import { requirePort } from './view-port.js';

const SIGNALS_FILE_HEADER = 'Filetype: IR signals file';

export function initRecoveryView() {
  onClick('recoveryRefresh', openRecoveryView);
  onFileChosen('recoveryWebConfigBtn', 'recoveryWebConfigFile', installWebConfig);
  onClick('recoveryPrepareSd', prepareSdCard);
  onClick('recoveryBackupBtn', backUp);
  onFileChosen('recoveryLoadBackupBtn', 'recoveryBackupFile',
    file => sendRecoveryFile(file, 'recoveryLoadBackupBtn', 'Restore Backup'));
  onFileChosen('recoveryLoadIrBtn', 'recoveryIrFile',
    file => sendRecoveryFile(file, 'recoveryLoadIrBtn', 'Load .IR File'));
  onClick('recoveryResetBtn', resetToFactorySettings);
}

export function openRecoveryView() {
  loadPorts('recoveryPort');
}

/* Disables the button of an action until it has finished. */
async function whileDisabled(buttonId, action) {
  const button = byId(buttonId);
  button.disabled = true;
  try {
    await action();
  } finally {
    button.disabled = false;
  }
}

function backUp() {
  if (confirm('Save a backup of the remote to this computer?\n\n' + BACKUP_WARNING)) backUpRemote('recovery');
}

function installWebConfig(file) {
  const port = requirePort('recovery');
  if (!port) return;
  if (!confirm(`Install ${file.name} as www/index.html on the remote's SD card?\n\nClose Arduino Serial Monitor first.`)) return;
  whileDisabled('recoveryWebConfigBtn', async () => {
    showTransfer('Preparing…', '', 0, file.size);
    const answer = await postFile('/usb/install-webconfig?port=' + encodeURIComponent(port), file);
    if (answer.error) showTransfer(answer.error, 'err');
    else await followTransfer();
  });
}

/*
  Both Recovery file slots share this. The server decides from the contents
  whether a file is a Flipper signals file (-> /devices) or OpenRemote JSON
  (-> /backups, then apply it), so the only difference between the
  two slots is which button to re-enable and what to call the failure.
*/
function sendRecoveryFile(file, buttonId, title) {
  const port = requirePort('recovery');
  if (!port) return;
  whileDisabled(buttonId, async () => {
    showTransfer('Checking the file…', '', 0, file.size);
    const query = `?port=${encodeURIComponent(port)}&name=${encodeURIComponent(file.name)}`;
    if (!await mayOverwrite(file, query)) {
      showTransfer('Cancelled - the existing device was kept.');
      return;
    }
    const answer = await postFile('/usb/load-file' + query, file);
    if (answer.error) {
      showTransfer(answer.error, 'err');
      alert(`${title} failed\n\n${answer.error}`);
      return;
    }
    setViewMessage('recovery', `Sending ${answer.name}` + (answer.backup ? ` — ${answer.summary}` : '…'));
    if (await followTransfer() && answer.backup) await restoreBackup(port, answer.name);
  });
}

/* Only a Flipper .ir can collide with an existing file in /devices, and
   only the file's contents tell us that - so read the first line here
   rather than trusting the extension. */
async function mayOverwrite(file, query) {
  const head = await file.slice(0, SIGNALS_FILE_HEADER.length).text();
  if (head !== SIGNALS_FILE_HEADER) return true;
  const { exists } = await getJson('/usb/ir-exists' + query);
  return !exists || confirm(`"${file.name}" already exists in /devices on this remote.\n\nOverwrite it?`);
}

/*
  Loading a backup means applying it: no confirmation, no "applied" dialog.
  The remote shows the restoring overlay and progress bar on its own screen
  while Studio waits here for the result.
*/
async function restoreBackup(port, name) {
  setViewMessage('recovery', `Restoring ${name} on the remote - follow the progress on its screen…`);
  const answer = await postJson('/usb/restore-backup', { port, name });
  if (answer.error) {
    setViewMessage('recovery', 'Restore failed: ' + answer.error, 'err');
    alert('Restore failed\n\n' + answer.error);
    return;
  }
  setViewMessage('recovery', `Restored ${name}. ` + (answer.restarting
    ? 'The remote restarts to read its Bluetooth pairings.'
    : 'The remote is reloading its configuration.'), 'ok');
}

async function resetToFactorySettings() {
  const port = requirePort('recovery');
  if (!port || !await offerBackup('recovery')) return;
  if (!confirm('Erase user data on the remote?\n\nDevices, activities, macros, custom icons and themes, saved Wi-Fi and settings are removed from the SD card. WebConfig, firmware, SD backups and Default libraries are kept.\n\nThe remote restarts afterwards.')) return;
  whileDisabled('recoveryResetBtn', async () => {
    showTransfer('Erasing user data on the remote…');
    const answer = await postJson('/usb/factory-reset', { port });
    if (answer.error) showTransfer('Factory reset failed: ' + answer.error, 'err');
    else showTransfer('User data erased. The remote is restarting.', 'ok');
  });
}
