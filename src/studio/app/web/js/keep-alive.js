/* Studio stops when no page has contacted it for 15 seconds. An open dialog
   (alert, confirm) pauses this page and its polling, but not a worker, so
   this keeps Studio running while a question waits for its answer. */
export function keepStudioRunning() {
  const url = JSON.stringify(location.origin + '/setup/status');
  const source = `setInterval(() => fetch(${url}).catch(() => {}), 3000);`;
  window.keepAliveWorker = new Worker(URL.createObjectURL(new Blob([source], { type: 'text/javascript' })));
}
