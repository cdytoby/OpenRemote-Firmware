/* Starts and follows the one job that Studio can run for the Setup, Dock and
   Recovery tabs. */
import { getJson, postJson } from './api.js';
import { renderJobProgress, setViewMessage } from './job-progress.js';
import { loadSetupSelection, setSetupBusy } from './setup-state.js';

const POLL_MS = 500;

const finishHandlers = [];
let waiting = [];
let finishedJobId = null;

/* handler(state) runs after every job, also one that failed. */
export function onJobFinished(handler) {
  finishHandlers.push(handler);
}

/* Returns the job's last state, or null if it did not start. */
export async function runJob({ view, path, payload, status, failureTitle, failureHint = '' }) {
  renderJobProgress(view, { progress: 0, status, log: [] });
  setSetupBusy(true);
  const finished = new Promise(resolve => waiting.push(resolve));
  const answer = await postJson(path, payload);
  if (!answer.error && !answer.cancelled) return finished;
  setSetupBusy(false);
  setViewMessage(view, answer.error || 'Cancelled. Nothing was changed.', answer.error ? 'err' : '');
  if (answer.error) alert([failureTitle, answer.error, failureHint].filter(Boolean).join('\n\n'));
  return null;
}

export async function pollJob() {
  const state = await getJson('/setup/status');
  if ('running' in state) followJob(state);
  setTimeout(pollJob, POLL_MS);
}

function followJob(state) {
  /* The page just opened, and this job finished before that. */
  if (finishedJobId === null && !state.running) finishedJobId = state.id;
  if (state.id === finishedJobId) return;
  if (state.running) {
    renderJobProgress(state.view, state);
    setSetupBusy(true);
    return;
  }
  finishedJobId = state.id;
  /* The page waits for the answer to a detection, and shows that instead. */
  if (state.operation === 'detect') return;
  renderJobProgress(state.view, state);
  setSetupBusy(false);
  loadSetupSelection();
  const resolvers = waiting;
  waiting = [];
  resolvers.forEach(resolve => resolve(state));
  finishHandlers.forEach(handler => handler(state));
}
