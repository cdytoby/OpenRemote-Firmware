import { getJson } from './api.js';
import { initDockView, openDockView } from './dock-view.js';
import { byId } from './dom.js';
import { initBrowser, reloadBrowser } from './irdb-browser.js';
import { initBuilder } from './irdb-builder.js';
import { keepStudioRunning } from './keep-alive.js';
import { initNavigation } from './navigation.js';
import { initRecoveryView, openRecoveryView } from './recovery-view.js';
import { initRemoteConnect } from './remote-connect.js';
import { initSdCard } from './sd-card.js';
import { pollJob } from './setup-job.js';
import { initSetupView, openSetupView } from './setup-view.js';

async function showVersion() {
  const { version } = await getJson('/app/ping');
  if (version) byId('sidebarVersion').textContent = 'v' + version;
}

keepStudioRunning();
initNavigation({ setup: openSetupView, dock: openDockView, recovery: openRecoveryView, browser: reloadBrowser });
initRemoteConnect();
initSetupView();
initDockView();
initSdCard();
initRecoveryView();
initBuilder();
initBrowser();
openSetupView();
pollJob();
showVersion();
