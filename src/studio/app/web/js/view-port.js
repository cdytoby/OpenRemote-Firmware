import { byId } from './dom.js';
import { setViewMessage } from './job-progress.js';

export function viewPort(view) {
  return byId(view + 'Port').value;
}

/* The USB port chosen in a view. Without one, says so there and returns ''. */
export function requirePort(view) {
  const port = viewPort(view);
  if (!port) setViewMessage(view, `Plug in the ${view === 'dock' ? 'dock' : 'remote'} and choose its USB serial port.`, 'err');
  return port;
}
