import { getJson } from './api.js';
import { formatBytes } from './format.js';
import { setViewMessage, setViewProgress } from './job-progress.js';

const POLL_MS = 300;

export function showTransfer(message, type, sent = 0, total = 0) {
  const percent = total ? Math.round(sent * 100 / total) : 0;
  const counter = total ? `  ${formatBytes(sent)} / ${formatBytes(total)}  (${percent}%)` : '';
  setViewMessage('recovery', message + counter, type);
  setViewProgress('recovery', percent);
}

/* Follows the file that Studio is sending. True once the remote has it. */
export async function followTransfer() {
  for (;;) {
    const state = await getJson('/usb/transfer-status');
    if (state.error) {
      showTransfer(state.status || state.error, 'err', state.sent, state.total);
      return false;
    }
    showTransfer(state.status, state.done ? 'ok' : '', state.sent, state.total);
    if (state.done) return true;
    await new Promise(resolve => setTimeout(resolve, POLL_MS));
  }
}
