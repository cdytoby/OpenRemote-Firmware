import { byId } from './dom.js';
import { formatBytes } from './format.js';

/*
  One renderer per view. Every tab owns a <view>Status / <view>Bar /
  <view>Log trio, and a job carries the view that started it, so progress can
  only ever be written to the tab that owns it. Setup and Recovery previously
  shared one job channel with each element routed by hand, which leaked the
  bar, the status line and the log into the wrong tab on three separate
  occasions - this makes that structurally impossible.
*/
export function renderJobProgress(view, state) {
  const done = state.done && !state.error;
  let message = state.error || state.status;
  /* Show the KB/MB counter while bytes are actually moving, so a large
     file (index.html is ~1.5 MB) does not look stalled. */
  if (!state.error && !done && state.bytesTotal > 0) {
    message += `  ${formatBytes(state.bytesSent)} / ${formatBytes(state.bytesTotal)}`;
  }
  setViewMessage(view, message, state.error ? 'err' : done ? 'ok' : '');
  setViewProgress(view, done ? 100 : state.progress);
  const log = byId(view + 'Log');
  log.textContent = state.log.join('\n');
  log.style.display = state.log.length ? 'block' : 'none';
  log.scrollTop = log.scrollHeight;
}

/* type is '', 'ok' or 'err'. */
export function setViewMessage(view, message, type = '') {
  const status = byId(view + 'Status');
  status.className = ('setupStatus ' + type).trim();
  status.textContent = message;
}

export function setViewProgress(view, percent) {
  byId(view + 'Bar').style.width = percent + '%';
}
