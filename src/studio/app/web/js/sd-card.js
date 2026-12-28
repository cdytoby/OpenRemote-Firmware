import { offerBackup } from './backup.js';
import { formatBytes } from './format.js';
import { setViewMessage } from './job-progress.js';
import { onJobFinished, runJob } from './setup-job.js';
import { postSetup, setup } from './setup-state.js';
import { requirePort } from './view-port.js';

const SD_OPERATIONS = ['remote-sd', 'install-all'];

export function initSdCard() {
  onJobFinished(state => {
    if (SD_OPERATIONS.includes(state.operation)) showSdCardResult(state);
  });
}

/* The Recovery tab's Prepare SD Card. */
export async function prepareSdCard() {
  const port = requirePort('recovery');
  if (!port || !await chooseMissingWebConfig('recovery') || !await offerBackup('recovery')) return;
  if (!confirm(`Erase and set up the SD card inside the remote?\n\nThis formats the card. EVERYTHING on it is erased: devices, activities, macros, custom icons and themes, the infrared database and all backups on the card. This cannot be undone.\n\nStudio then installs WebConfig ${setup.selection.webConfig.version}, Default icons and Default themes.\n\nClose Arduino Serial Monitor before continuing.`)) return;
  runJob({
    view: 'recovery', path: '/setup/prepare-remote-sd', payload: { port, recovery: true },
    status: 'Preparing the SD card inside the remote…',
    failureTitle: 'Prepare SD Card could not start',
  });
}

/* A formatted card needs a WebConfig and Studio carries none of its own, so ask
   for one unless it was chosen before. */
async function chooseMissingWebConfig(view) {
  if (setup.selection.webConfig) return true;
  setViewMessage(view, 'Choose the WebConfig .html file to install…');
  const answer = await postSetup('/setup/choose-webconfig');
  if (answer.error) setViewMessage(view, answer.error, 'err');
  else if (answer.cancelled) setViewMessage(view, 'WebConfig selection cancelled.');
  return !!setup.selection.webConfig;
}

async function showSdCardResult(state) {
  if (state.cardUnreadable && await offerCardFormat(state.port)) return;
  if (state.error) alert(failureText(state));
  else alert(summaryText(state));
}

/* Setup Remote installed the firmware, but the remote cannot read its SD
   card. Returns false if the user does not want it formatted, or chooses no WebConfig
   for it. */
async function offerCardFormat(port) {
  if (!confirm('The firmware is installed, but the remote cannot read its SD card.\n\nFormat the card now and finish the setup? Everything on it will be erased.\n\nIf no card is inserted, insert one first. If the card should already hold your OpenRemote files, cancel, reinsert it and press Install again.')) return false;
  if (!await chooseMissingWebConfig('setup')) return false;
  runJob({
    view: 'setup', path: '/setup/prepare-remote-sd', payload: { port, recovery: false },
    status: 'Starting…', failureTitle: 'The SD card could not be formatted',
  });
  return true;
}

function failureText(state) {
  return state.view === 'recovery'
    ? `Prepare SD Card failed\n\n${state.error}\n\nCheck that the card is inserted properly and try again. If it keeps failing, try another card, or format it on a computer as FAT32 with Master Boot Record and run Setup Remote.`
    : `Setup did not finish\n\n${state.error}\n\nCheck that the card is inserted properly and press Install again. Recovery > Prepare SD Card formats the card, which erases everything on it.`;
}

function summaryText(state) {
  const lines = [
    'SD card prepared over USB.', '',
    `Folders created:  ${state.foldersCreated}` + (state.foldersTotal ? ` of ${state.foldersTotal} required` : ''),
    `Folders already present:  ${state.foldersTotal ? state.foldersTotal - state.foldersCreated : '—'}`,
    `Files copied:  ${state.filesInstalled}  (${formatBytes(state.bytesInstalled)})`,
    `Files skipped (already present):  ${state.filesSkipped}`,
  ];
  if (state.cardMb) lines.push(`Card size:  ${state.cardMb} MB`);
  if (state.webConfigMissing) lines.push('', 'The SD card has no WebConfig. Install one with Recovery > Install WebConfig.');
  lines.push('', 'The remote is ready. Reboot it if it is not already showing the OpenRemote UI.');
  return lines.join('\n');
}
