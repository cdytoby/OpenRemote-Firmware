import { runJob } from './setup-job.js';
import { requirePort } from './view-port.js';

export const BACKUP_WARNING = 'The file contains your Wi-Fi passwords and logins in readable form, so keep it private.';

/* True once the file is on this computer. */
export async function backUpRemote(view) {
  const port = requirePort(view);
  if (!port) return false;
  const state = await runJob({
    view, path: '/usb/backup', payload: { port, view },
    status: 'Choose where to save the backup…',
    failureTitle: 'No backup was saved, and nothing else was done',
  });
  if (state?.error) alert('No backup was saved, and nothing else was done\n\n' + state.error);
  return !!state && !state.error;
}

/* Before something that erases. False means stop: a wanted backup failed. */
export async function offerBackup(view) {
  if (!confirm(`Save a backup of the remote to this computer first?\n\n${BACKUP_WARNING}\n\nCancel continues without a backup. You are asked again before anything is erased.`)) return true;
  return backUpRemote(view);
}
