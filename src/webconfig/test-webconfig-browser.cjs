// Opens WebConfig in a hidden browser, against a pretend remote, and clicks through it.
// Needs Node.js 22 and Edge, Chrome or Chromium; BROWSER can hold the path of another one. Run with
// node src/webconfig/test-webconfig-browser.cjs src/webconfig/WebConfig.html
// Add 1/3, 2/3 or 3/3 to run only that part, so that the parts can run at the same time.
const fs = require('node:fs');
const http = require('node:http');
const os = require('node:os');
const path = require('node:path');
const assert = require('node:assert/strict');
const {spawn} = require('node:child_process');
const html = fs.readFileSync(process.argv[2]);
const [part, parts] = (process.argv[3] || '1/1').split('/').map(Number);

// ---- The pretend remote. It keeps what WebConfig sends, like the real one.
let remote;
function newRemote() {
  const device = (id, ...commands) => ({id, name: id.toUpperCase(), transport: 'ir',
    commands: commands.map((name, index) => ({id: id + (index + 1), name, ir: {protocol: 'NEC', value: '1'}}))});
  const page = (id, more) => ({deviceId: id, name: id.toUpperCase(), items: [], physicalBindings: {},
    smartBindingsApplied: true, ...more});
  const more = Array.from({length: 12}, (_, index) => `extra${index + 1}`);
  remote = {
    poweredOn: ['amp'], posts: [],
    config: {
      devices: [device('tv', 'Power', 'Power Off', 'Input'), device('amp', 'Power', 'Power Off', 'Input'),
        device('fan', 'Power', 'Power Off'), ...more.map(id => device(id, 'Power'))],
      devicePages: [
        page('tv', {powerTracking: {enabled: false, onCommandId: 'tv1', offCommandId: 'tv2'}}),
        page('amp', {powerTracking: {enabled: true, onCommandId: 'amp3', offCommandId: ''}}),
        page('fan'), ...more.map(id => page(id))],
      activities: [{id: 'a1', name: 'Watch', pageItems: [], physicalBindings: {},
        steps: [{type: 'macro', macroId: 'm0', macroName: 'Start'}]}],
      macros: [{id: 'm0', name: 'Start', steps: [
        {type: 'command', deviceId: 'amp', commandId: 'amp3', commandName: 'Input'},
        {type: 'command', deviceId: 'fan', commandId: 'fan1', commandName: 'Power'}]}, {id: 'm1', name: 'Louder', steps: [{type: 'command', deviceId: 'tv', commandId: 'tv3', commandName: 'Input'}]}],
      themes: [],
      pages: [{name: 'Settings', pageType: 'settings', items: []}, {name: 'Activities', pageType: 'activities',
        items: [{id: 'i1', type: 'activity', refId: 'a1', name: 'Watch', slot: 0}]}]
    }
  };
}
const server = http.createServer((request, response) => {
  const chunks = [];
  request.on('data', chunk => chunks.push(chunk));
  request.on('end', () => {
    const answer = (body, code = 200, type = 'application/json') => {
      response.writeHead(code, {'Content-Type': type});
      response.end(Buffer.isBuffer(body) ? body : JSON.stringify(body));
    };
    const url = request.url.split('?')[0];
    const body = Buffer.concat(chunks).toString();
    if (request.method === 'POST') remote.posts.push(url);
    if (url === '/') return answer(html, 200, 'text/html');
    if (url === '/api/status') {
      return answer({ok: true, firmwareVersion: '7.1.0', ...(remote.poweredOn && {poweredOn: remote.poweredOn})});
    }
    // Without the upload in pieces, WebConfig sends the configuration as one form.
    if (url.startsWith('/api/upload/')) return answer({ok: false, error: 'Not found'}, 404);
    if (url === '/api/config' && request.method === 'POST') {
      remote.config = JSON.parse(body.slice(body.indexOf('\r\n\r\n') + 4, body.lastIndexOf('\r\n--')));
      return answer({ok: true});
    }
    if (url === '/api/config') return answer(remote.config);
    if (url === '/api/ir/learn/status') return answer({ok: true, state: 'captured', ir: {type: 'raw', frequency: 38000, data: '9000 4500 560'}});
    if (url === '/api/homeassistant/status') return answer({ok: true, configured: true, enabled: true, connected: true});
    if (url === '/api/homeassistant/discover') {
      const entity = (entityId, name, onService, offService) => ({entityId, name, state: 'off', onService, offService});
      return answer({ok: true, total: 9, entities: [
        entity('script.movie', 'Movie night', 'script.turn_on', 'homeassistant.turn_off'),
        entity('script.off', 'Power Off', 'script.turn_on', 'homeassistant.turn_off'),
        entity('light.desk', 'Desk', 'homeassistant.turn_on', 'homeassistant.turn_off')]});
    }
    if (url === '/api/devices/power') {
      const {deviceId, on} = JSON.parse(body);
      if (deviceId === 'extra1') return answer({ok: false, error: 'Sync first.'}, 404);
      remote.poweredOn = remote.poweredOn.filter(id => id !== deviceId).concat(on ? deviceId : []);
    }
    answer({ok: true});
  });
});

// ---- The browser, over its DevTools connection.
function findBrowser() {
  const folders = [process.env.ProgramFiles, process.env['ProgramFiles(x86)'], process.env.LOCALAPPDATA].filter(Boolean);
  const names = ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'microsoft-edge'];
  const found = [
    process.env.BROWSER,
    ...folders.flatMap(folder => [path.join(folder, 'Google/Chrome/Application/chrome.exe'),
      path.join(folder, 'Microsoft/Edge/Application/msedge.exe')]),
    '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
    ...(process.env.PATH || '').split(path.delimiter).flatMap(folder => names.map(name => path.join(folder, name)))
  ].find(file => file && fs.existsSync(file));
  if (!found) throw new Error('No browser found. Install Edge, Chrome or Chromium, or put its path in BROWSER.');
  return found;
}
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
async function waitFor(what, test) {
  for (const end = Date.now() + 15000; Date.now() < end; await sleep(50)) {
    const result = await test();
    if (result) return result;
  }
  throw new Error('Waited too long for ' + what);
}

const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'webconfig-test-'));
let browser, socket, session, address, lastId = 0;
let dialogs = [], pageErrors = [];
const waiting = new Map();
function send(method, params = {}) {
  return new Promise((resolve, reject) => {
    waiting.set(++lastId, {resolve, reject});
    socket.send(JSON.stringify({id: lastId, method, params, sessionId: session}));
  });
}
async function startBrowser() {
  browser = spawn(findBrowser(), ['--headless=new', '--remote-debugging-port=0', '--user-data-dir=' + profile,
    '--no-first-run', '--no-default-browser-check', '--disable-gpu', 'about:blank'], {stdio: 'ignore'});
  browser.on('error', () => {});
  const portFile = path.join(profile, 'DevToolsActivePort');
  const [port, target] = await waitFor('the browser to start', () => {
    try {
      const lines = fs.readFileSync(portFile, 'utf8').split('\n');
      return lines[1] && lines;
    } catch { return null; }
  });
  socket = new WebSocket(`ws://127.0.0.1:${port}${target}`);
  await new Promise((resolve, reject) => { socket.onopen = resolve; socket.onerror = reject; });
  socket.onmessage = event => {
    const message = JSON.parse(event.data);
    if (message.id) {
      const {resolve, reject} = waiting.get(message.id);
      waiting.delete(message.id);
      return message.error ? reject(new Error(message.error.message)) : resolve(message.result);
    }
    if (message.method === 'Runtime.exceptionThrown') {
      const details = message.params.exceptionDetails;
      pageErrors.push((details.exception && details.exception.description) || details.text);
    }
    if (message.method === 'Page.javascriptDialogOpening') {
      dialogs.push(message.params.message);
      send('Page.handleJavaScriptDialog', {accept: true}).catch(() => {});
    }
  };
  const {targetInfos} = await send('Target.getTargets');
  const {targetId} = targetInfos.find(info => info.type === 'page');
  session = (await send('Target.attachToTarget', {targetId, flatten: true})).sessionId;
  await send('Page.enable');
  await send('Runtime.enable');
}

// Runs a function in the page.
async function inPage(code, ...values) {
  const {result, exceptionDetails} = await send('Runtime.evaluate', {
    expression: `(${code})(...${JSON.stringify(values)})`, returnByValue: true, awaitPromise: true});
  if (exceptionDetails) throw new Error((exceptionDetails.exception || {}).description || exceptionDetails.text);
  return result.value;
}
async function open(width = 1280, height = 900, state = 'Synchronised') {
  const activities = remote.config.activities.length > 0;
  await send('Emulation.setDeviceMetricsOverride', {width, height, deviceScaleFactor: 1, mobile: false});
  await send('Page.navigate', {url: 'about:blank'});
  await send('Page.navigate', {url: address});
  await waitFor('WebConfig to load', () => inPage((count, activities, state) =>
    document.querySelectorAll('.addedDeviceItem').length === count &&
    !!document.querySelector('[data-open-activity]') === activities &&
    document.getElementById('syncStatusText').textContent === state, remote.config.devices.length, activities, state));
  await sleep(300);   // the status, which arrives separately
}
// Clicks with the mouse, so it fails if something else is in front.
async function click(selector, index = 0) {
  const at = await inPage(async (selector, index) => {
    const element = document.querySelectorAll(selector)[index];
    if (!element) return selector + ' does not exist';
    element.scrollIntoView({block: 'center', behavior: 'instant'});
    await new Promise(requestAnimationFrame);
    const box = element.getBoundingClientRect();
    const x = box.x + box.width / 2, y = box.y + box.height / 2;
    const hit = document.elementFromPoint(x, y);
    return element === hit || element.contains(hit) ? {x, y} :
      selector + ' is hidden or covered by ' + (hit ? hit.outerHTML.slice(0, 100) : 'nothing');
  }, selector, index);
  if (typeof at === 'string') throw new Error(at);
  for (const type of ['mousePressed', 'mouseReleased']) {
    await send('Input.dispatchMouseEvent', {type, ...at, button: 'left', clickCount: 1});
  }
}
const showTab = name => inPage(name => document.getElementById('tab-' + name).click(), name);
const choose = (selector, value, index = 0) => inPage((selector, value, index) => {
  const select = document.querySelectorAll(selector)[index];
  if (![...select.options].some(option => option.value === value)) throw new Error(value + ' cannot be chosen');
  select.value = value;
  select.dispatchEvent(new Event('change', {bubbles: true}));
}, selector, value, index);
const syncText = () => inPage(() => document.getElementById('syncStatusText').textContent);
async function sync() {
  assert.equal(await syncText(), 'Click here to Sync');
  await click('#syncStatusPill');
  await waitFor('the sync', async () => await syncText() === 'Synchronised' && remote.posts.includes('/api/config'));
}
const powerMemory = () => inPage(() => [...document.querySelectorAll('.powerMemoryPanel')].slice(0, 3).map(panel =>
  [panel.querySelector('.switch input').checked, ...[...panel.querySelectorAll('select')].map(select => select.value)]));
// The badges, and which of Mark ON and Mark OFF can be clicked.
const badges = () => inPage(() => [...document.querySelectorAll('.powerMemoryPanel')].slice(0, 3).map(panel =>
  [panel.querySelector('.powerStateBadge').textContent, ...[...panel.querySelectorAll('.powerMemoryCorrection button')]
    .filter(button => !button.disabled).map(button => button.textContent)].join(' / ')));
async function showDeviceCommands(index) {
  await showTab('devices');
  await click('#tab-devices ~ * .irdbExpand', index);
}
async function discoverEntities(...ticked) {
  await waitFor('the saved connection', () => inPage(() =>
    !/Checking/.test(document.getElementById('haWizardStatus').textContent)));
  await click('#haDiscoverBtn');
  await waitFor('the entities', () => inPage(() => document.querySelectorAll('#haEntityList input').length === 3));
  for (const index of ticked) await click('#haEntityList input', index);
}
async function openHaWizard(...ticked) {
  await showTab('devices');
  await click('#addDeviceBtn');
  await click('[data-device-wizard-choice="homeassistant"]');
  await discoverEntities(...ticked);
}
async function addCommandTo(name) {
  await showTab('devices');
  await click('.addedDeviceItem .sdDots', await inPage(name =>
    [...document.querySelectorAll('.addedDeviceName')].findIndex(item => item.textContent === name), name));
  await inPage(() => [...document.querySelectorAll('button')].filter(button =>
    button.offsetWidth && button.textContent.trim() === 'Add command').at(-1).click());
}
const typeInto = (selector, value) => inPage((selector, value) => {
  const input = document.querySelector(selector);
  input.value = value;
  input.dispatchEvent(new Event('input', {bubbles: true}));
}, selector, value);
async function learn(name) {
  const before = await inPage(() => document.querySelectorAll('.learnedCodeItem').length);
  await typeInto('#learnButtonName', name);
  await click('#learnButtonBtn');
  await waitFor('the learned button', () => inPage(before =>
    document.querySelectorAll('.learnedCodeItem').length === before + 1, before));
}
const haDevices = () => remote.config.devices.filter(device => device.transport === 'homeassistant').map(device =>
  [device.name, ...device.commands.map(({name, homeAssistant}) =>
    `${name}: ${homeAssistant.service} ${homeAssistant.entityId}`)]);
const powerButton = '[data-physical-button="Power"]';

// ---- The tests.
const tests = {
  async 'a click opens an activity'() {
    await open();
    await click('[data-open-activity]');
    await waitFor('the activity', () => inPage(() =>
      document.querySelector('[data-page-dots]').getAttribute('aria-label') === 'Page 3 of 3'));
  },

  async 'the Power button can leave the activity, and keeps it'() {
    await open();
    await click('[data-open-activity]');
    await sleep(300);
    await click(powerButton);
    await choose('#physicalSourceSelect', 'remote');
    await choose('#physicalActionSelect', 'allOff');
    await click('#physicalSaveBtn');
    await sync();
    assert.equal(remote.config.activities[0].physicalBindings.Power.type, 'allOff');
    await open();
    await click('[data-open-activity]');
    await sleep(300);
    assert.match(await inPage(selector => document.querySelector(selector).title, powerButton), /Leave activity/);
  },

  async 'a button can be a macro'() {
    await open();
    await click('[data-open-activity]');
    await sleep(300);
    await click(powerButton);
    await choose('#physicalSourceSelect', 'macros');
    await choose('#physicalActionSelect', 'm1');
    await click('#physicalSaveBtn');
    await sync();
    const {type, macroId} = remote.config.activities[0].physicalBindings.Power;
    assert.deepEqual([type, macroId], ['macro', 'm1']);
  },

  async 'a device can be activated without an activity'() {
    await open();
    await click('[data-open-activity]');
    await sleep(300);
    await showTab('devices');
    await click('.deviceActivateBtn', 2);
    await sleep(300);
    const shown = () => inPage(() => [document.getElementById('tab-home').checked,
      document.getElementById('screenNavLabel').textContent, scrollY]);
    assert.deepEqual(await shown(), [true, 'FAN · Page 3 of 3', 0]);
    await click(powerButton);
    await choose('#physicalActionSelect', 'fan2');
    await click('#physicalSaveBtn');
    await click('#prevPageBtn');
    assert.deepEqual((await shown())[1], 'Activities · Page 2 of 2');
    await sync();
    assert.equal(remote.config.devicePages.find(page => page.deviceId === 'fan').physicalBindings.Power.commandId, 'fan2');
    assert.deepEqual(remote.config.activities[0].physicalBindings, {});
  },

  async 'a device opened from an activity comes after its page'() {
    await open();
    await click('[data-open-activity]');
    await sleep(300);
    const label = () => inPage(() => document.getElementById('screenNavLabel').textContent);
    for (const index of [0, 1]) {
      await inPage(() => [...document.querySelectorAll('.pageTitleButton')].find(b => b.offsetWidth).click());
      await click('.pageDropdown.open .pageDropItem', index);
      await sleep(300);
      assert.equal(await label(), ['TV', 'AMP'][index] + ' · Page 4 of 4');
    }
    await click('#prevPageBtn');
    assert.equal(await label(), 'Watch · Page 3 of 3');
  },

  async 'a widget can be added to the page of a device'() {
    await open();
    await showTab('devices');
    await click('.deviceActivateBtn', 2);
    await sleep(300);
    await click('#designerAddWidgetBtn');
    await choose('#canvasWidgetSelect', 'battery');
    await click('#canvasItemSaveBtn');
    await sync();
    const items = remote.config.devicePages.find(page => page.deviceId === 'fan').items;
    assert.deepEqual(items.map(item => [item.type, item.commandId || item.widget, item.slot]),
      [['button', 'fan1', 0], ['button', 'fan2', 1], ['widget', 'battery', 3]]);
  },

  async 'the Activities page always matches the list of activities'() {
    const activity = (id, name) => ({...structuredClone(remote.config.activities[0]), id, name});
    remote.config.activities.push(activity('a2', 'Listen'), activity('a3', 'Play'));
    // One tile of a deleted activity, one twice, one missing, a gap, and a widget in the third row.
    const tile = (id, refId) => ({id, type: 'activity', refId, name: 'Old name'});
    remote.config.pages[1].items = [tile('i1', 'gone'), tile('i2', 'a2'), {id: 'w', type: 'widget', widget: 'battery', size: 'slim'},
      {id: 's', type: 'spacer'}, tile('i3', 'a2'), tile('i4', 'a1')];
    await open();
    const shown = () => inPage(() => [...document.querySelectorAll('.designerRemoteLcd .lcdGridItem')].map(tile =>
      tile.classList.contains('widget') ? '*' : tile.querySelector('.lcdGridLabel').textContent).join(' '));
    const listed = () => inPage(() => [...document.querySelectorAll('#activityListPanel .activityName')].map(e => e.textContent).join(' '));
    assert.equal(await shown(), 'Watch Listen * Play');
    // Rename a tile.
    await inPage(() => document.querySelector('.designerRemoteLcd .lcdGridItem').dispatchEvent(new MouseEvent('dblclick')));
    assert.equal(await inPage(() => !!document.getElementById('canvasActivitySelect').offsetWidth), false);
    assert.equal(await inPage(() => document.getElementById('canvasItemDeleteBtn').textContent), 'Delete activity');
    await typeInto('#canvasItemName', 'Cinema');
    await click('#canvasItemSaveBtn');
    assert.equal(await shown(), 'Cinema Listen * Play');
    assert.equal(await listed(), 'Cinema Listen Play');
    // Drag the first tile onto the second.
    await inPage(() => {
      const [first, second] = [...document.querySelectorAll('.designerRemoteLcd .lcdGridItem')].map(tile => tile.getBoundingClientRect());
      const at = (type, box, target) => target.dispatchEvent(new PointerEvent(type,
        {bubbles: true, cancelable: true, pointerId: 1, button: 0, buttons: 1, clientX: box.left + box.width * .7, clientY: box.top + box.height / 2}));
      const tile = document.querySelector('.designerRemoteLcd .lcdGridItem');
      tile.setPointerCapture = () => {};
      at('pointerdown', first, tile);
      at('pointermove', second, document);
      at('pointerup', second, document);
    });
    assert.equal(await shown(), 'Listen Cinema * Play');
    assert.equal(await listed(), 'Listen Cinema Play');
    // Delete one from the list, one from its tile.
    await showTab('activities-buttons');
    await inPage(() => document.querySelector('#activityListPanel .deviceSmallBtn.danger').click());
    assert.equal(await shown(), 'Cinema Play *');
    await showTab('home');
    await inPage(() => document.querySelector('.designerRemoteLcd .lcdGridDelete').click());
    assert.match(dialogs.at(-1), /Delete activity “Cinema” and its page/);
    assert.equal(await listed(), 'Play');
    await sync();
    assert.deepEqual(remote.config.activities.map(entry => entry.name), ['Play']);
    assert.deepEqual(remote.config.pages[1].items.filter(item => item.type !== 'spacer').map(item => [item.refId || item.widget, item.slot]),
      [['a3', 0], ['battery', 6]]);
  },

  async 'without activities, the Screen Designer says to create one'() {
    const noted = () => inPage(() => !!document.getElementById('designerFirstSteps').offsetWidth);
    await open();
    assert.equal(await noted(), false);
    remote.config.activities = [];
    remote.config.pages[1].items = [];
    await open();
    assert.equal(await noted(), true);
    assert.equal(await inPage(() => !!document.getElementById('designerAddActivityBtn').offsetWidth), false);
    await click('#designerFirstActivityBtn');
    await typeInto('#activityNameInput', 'Watch TV');
    await click('#saveActivityBtn');
    await showTab('home');
    assert.equal(await noted(), false);
    await waitFor('its tile', () => inPage(() => !!document.querySelector('[data-open-activity]')));
    await sync();
    assert.equal(remote.config.activities[0].name, 'Watch TV');
  },

  async 'an activity chooses a macro for entering and one for leaving'() {
    await open();
    await showTab('activities-buttons');
    const about = () => inPage(() => document.querySelector('#activityListPanel .activityMeta').textContent);
    assert.equal(await about(), 'Enter: macro “Start” · Leave: nothing');
    const press = (panel, text, index = 0) => inPage((panel, text, index) => [...document.querySelectorAll(
      `#${panel} .activityLibraryItem`)][index].querySelectorAll('button').forEach(b => b.textContent === text && b.click()), panel, text, index);
    await press('activityListPanel', 'Edit');
    const visible = selector => inPage(selector => !!document.querySelector(selector).offsetWidth, selector);
    assert.equal(await visible('#activityStepAdder'), false);
    assert.equal(await inPage(() => document.getElementById('activityEnterMacro').value), 'm0');
    await choose('#activityEnterMacro', '');
    await choose('#activityLeaveMacro', 'm1');
    await click('#saveActivityBtn');
    assert.equal(await about(), 'Enter: nothing · Leave: macro “Louder”');
    await sync();
    const saved = () => [remote.config.activities[0].steps, remote.config.activities[0].leaveSteps];
    assert.deepEqual(saved(), [[], [{type: 'macro', macroId: 'm1', macroName: 'Louder'}]]);
    await open();
    await showTab('activities-buttons');
    assert.equal(await about(), 'Enter: nothing · Leave: macro “Louder”');
    await press('macroListPanel', 'Edit');
    assert.deepEqual([await visible('#activityStepAdder'), await visible('#activitySequences')], [true, false]);
    await click('#cancelActivityBtn');
    await press('macroListPanel', 'Delete', 1);
    assert.match(dialogs.at(-1), /enter or leave sequence of: Watch/);
    await sync();
    assert.deepEqual(saved(), [[], []]);
  },

  async 'the steps of an older activity become a macro, and its links go'() {
    const steps = [{type: 'command', deviceId: 'fan', commandId: 'fan1', commandName: 'Power'}, {type: 'macro', macroId: 'm1'}];
    const activity = remote.config.activities[0];
    activity.steps = structuredClone(steps);
    activity.pageItems = [{id: 'x', type: 'activity', refId: 'a2', name: 'Listen', slot: 0},
      {id: 'y', type: 'macro', refId: 'm1', name: 'Louder', slot: 3}];
    await open(1280, 900, 'Click here to Sync');
    await sync();
    const macro = remote.config.macros.at(-1);
    assert.equal(macro.name, 'Enter Watch');
    assert.deepEqual(macro.steps.map(step => step.commandId || step.macroId), ['power:on', 'm1']);
    assert.deepEqual(remote.config.activities[0].steps, [{type: 'macro', macroId: macro.id, macroName: macro.name}]);
    assert.deepEqual(remote.config.activities[0].pageItems.map(item => item.id), ['y']);
    await open();   // and only once
    assert.equal(remote.config.macros.length, 3);
    await click('[data-open-activity]');
    await sleep(300);
    assert.equal(await inPage(() => !!document.getElementById('designerAddActivityBtn').offsetWidth), false);
  },

  async 'changing the activity leaves shared devices on'() {
    const step = (deviceId, commandId) => ({type: 'command', deviceId, commandId, commandName: commandId});
    const use = macroId => [{type: 'macro', macroId}];
    const [first] = remote.config.activities;
    remote.config.macros.push({id: 'off', name: 'Off', steps: [step('fan', 'power:off'), step('tv', 'tv1')]},
      {id: 'on', name: 'On', steps: [step('fan', 'power:on')]});
    first.steps = [];
    first.leaveSteps = use('off');
    remote.config.activities.push({...structuredClone(first), id: 'a2', name: 'Listen', steps: use('on'), leaveSteps: []});
    remote.poweredOn = ['fan'];
    await open();
    const enter = async index => {
      await showTab('activities-buttons');
      await inPage(index => [...document.querySelectorAll('#activityListPanel .activityLibraryItem')][index]
        .querySelectorAll('button').forEach(b => b.textContent === 'Enter' && b.click()), index);
      return inPage(() => document.querySelector('.powerToastText').textContent);
    };
    assert.equal(await enter(0), 'The remote sends 0 commands.');
    assert.equal(await enter(1), 'The remote sends 1 command · 1 power command not needed.');
  },

  async 'a button on the screen can leave the activity'() {
    await open();
    await click('[data-open-activity]');
    await sleep(300);
    const add = async () => {
      await click('#designerAddButtonBtn');
      await choose('#canvasDeviceSelect', 'remote');
      assert.equal(await inPage(() => document.getElementById('canvasItemName').value), 'Leave activity');
      await click('#canvasItemSaveBtn');
    };
    await add();
    await showTab('devices');
    await click('.deviceActivateBtn', 2);
    await sleep(300);
    await add();
    await sync();
    const about = item => [item.type, item.action, item.deviceId, item.commandId, item.refId];
    const page = remote.config.devicePages.find(page => page.deviceId === 'fan');
    assert.deepEqual(remote.config.activities[0].pageItems.map(about), [['button', 'allOff', undefined, undefined, undefined]]);
    assert.deepEqual(about(page.items.at(-1)), ['button', 'allOff', undefined, undefined, undefined]);
  },

  async 'power memory adds Power On and Power Off everywhere'() {
    await open();
    const names = selector => inPage(selector => [...document.querySelectorAll(selector)].map(e => e.textContent), selector);
    const pills = index => inPage(index => [...document.querySelectorAll('.addedDeviceItem')[index]
      .querySelectorAll('.commandPill.power')].map(e => e.textContent), index);
    assert.deepEqual([await pills(0), await pills(1), await pills(2)], [[], ['Power On'], ['Power On', 'Power Off']]);
    // A button on the screen, a physical button, and a macro.
    await click('[data-open-activity]');
    await sleep(300);
    await click('#designerAddButtonBtn');
    await choose('#canvasDeviceSelect', 'fan');
    assert.deepEqual(await names('#canvasCommandSelect option'), ['Power On', 'Power Off', 'Power', 'Power Off']);
    await choose('#canvasCommandSelect', 'power:off');
    await click('#canvasItemSaveBtn');
    await click(powerButton);
    await choose('#physicalSourceSelect', 'device:fan');
    await choose('#physicalActionSelect', 'power:on');
    await click('#physicalSaveBtn');
    await showTab('activities-buttons');
    await click('#addMacroBtn');
    await choose('#activityDeviceSelect', '2');
    await choose('#activityCommandSelect', 'power:on');
    await click('#addCommandStepBtn');
    assert.deepEqual(await names('.activityStepMeta'), ['Only sent if the device is off']);
    await click('#saveActivityBtn');
    await sync();
    const activity = remote.config.activities[0];
    assert.equal(activity.pageItems[0].commandId, 'power:off');
    assert.deepEqual([activity.physicalBindings.Power.commandId, activity.physicalBindings.Power.label], ['power:on', 'FAN · Power On']);
    assert.deepEqual(remote.config.macros.at(-1).steps.map(step => [step.commandId, step.commandName]), [['power:on', 'Power On']]);
    // They are not commands of the device itself.
    assert.deepEqual(remote.config.devices.find(device => device.id === 'fan').commands.map(c => c.id), ['fan1', 'fan2']);
    // Switching power memory off asks first; saying no keeps it.
    await inPage(() => { window.confirm = message => { window.asked = message; return false; }; });
    await showDeviceCommands(2);
    const toggle = () => inPage(() => document.querySelectorAll('.powerMemoryPanel')[2].querySelector('.switch input').click());
    await toggle();
    assert.match(await inPage(() => window.asked), /“Power On” and “Power Off” of FAN/);
    assert.equal((await pills(2)).length, 2);
    await inPage(() => { window.confirm = () => true; });
    await toggle();
    assert.deepEqual(await pills(2), []);
  },

  async 'at most one activity is auto-active'() {
    remote.config.activities.push({id: 'a2', name: 'Listen', pageItems: [], physicalBindings: {}, steps: []});
    await open();
    await showTab('activities-buttons');
    const marked = () => inPage(() => [...document.querySelectorAll('.autoActiveBtn')]
      .map(button => button.getAttribute('aria-pressed') === 'true'));
    const saved = () => remote.config.activities.map(activity => !!activity.autoStart);
    assert.deepEqual(await marked(), [false, false]);
    await click('.autoActiveBtn', 0);
    assert.deepEqual(await marked(), [true, false]);
    await click('.autoActiveBtn', 1);
    assert.deepEqual(await marked(), [false, true]);
    await sync();
    assert.deepEqual(saved(), [false, true]);
    remote.posts = [];
    await open();
    await showTab('activities-buttons');
    assert.deepEqual(await marked(), [false, true]);
    // A copy is not marked, and editing keeps the mark.
    const press = (index, text) => inPage((index, text) => [...document.querySelectorAll('#activityListPanel .activityLibraryItem')][index]
      .querySelectorAll('button').forEach(button => button.textContent === text && button.click()), index, text);
    for (const text of ['Duplicate', 'Edit']) {
      await press(1, text);
      await inPage(() => document.getElementById('saveActivityBtn').click());
    }
    assert.deepEqual(await marked(), [false, true, false]);
    await click('.autoActiveBtn', 1);
    assert.deepEqual(await marked(), [false, false, false]);
    await sync();
    assert.deepEqual(saved(), [false, false, false]);
  },

  async 'the device list is completely visible'() {
    for (const [width, height] of [[1280, 900], [375, 812]]) {
      await open(width, height);
      const button = await inPage(() => [...document.querySelectorAll('.pageTitleButton')].findIndex(b => b.offsetWidth));
      await click('.pageTitleButton', button);
      const problems = await inPage(() => {
        const menu = document.querySelector('.pageDropdown.open');
        if (!menu) return ['it did not open'];
        const items = [...menu.querySelectorAll('.pageDropItem')];
        const wrong = items.length === 15 ? [] : [items.length + ' devices'];
        const box = menu.getBoundingClientRect();
        if (box.left < 0 || box.top < 0 || box.right > innerWidth || box.bottom > innerHeight) wrong.push('it is off the screen');
        for (const item of items) {
          item.scrollIntoView({block: 'nearest', behavior: 'instant'});
          const {left, right, top, height} = item.getBoundingClientRect();
          for (const x of [left + 12, right - 12]) {
            if (!item.contains(document.elementFromPoint(x, top + height / 2))) wrong.push(item.textContent + ' is cut off');
          }
        }
        return wrong;
      });
      assert.deepEqual(problems, [], `${width}x${height}`);
      await click('.pageDropdown.open .pageDropItem', 14);
      await waitFor('the device', () => inPage(() => /EXTRA12/.test(document.querySelector('.pageTitleButton').textContent) ||
        !!document.querySelectorAll('.pageDropItem')[14].classList.contains('active')));
    }
  },

  async 'press times are loaded and sent'() {
    const shown = () => inPage(() => ['touchMinHold', 'touchMaxHold', 'buttonMinPress', 'buttonMaxPress']
      .map(id => document.getElementById(id + 'Val').textContent));
    const hidden = () => inPage(() => document.getElementById('pressTimesSection').hidden);
    // With the keyboard: only real input counts as a change to sync.
    const press = async (id, key, times = 1) => {
      await showTab('settings');
      await inPage(id => document.getElementById(id).focus(), id);
      const code = {ArrowLeft: 37, ArrowRight: 39, Home: 36, End: 35}[key];
      for (let i = 0; i < times; i++) {
        for (const type of ['rawKeyDown', 'keyUp']) {
          await send('Input.dispatchKeyEvent', {type, key, code: key, windowsVirtualKeyCode: code});
        }
      }
    };
    const saved = () => ['touchMinHoldMs', 'touchMaxHoldMs', 'buttonMinPressMs', 'buttonMaxPressMs']
      .map(name => remote.config.settings[name]);
    remote.config.settings = {brightness: 72};
    await open();
    assert.equal(await hidden(), true);   // older firmware
    Object.assign(remote.config.settings,
      {touchMinHoldMs: 0, touchMaxHoldMs: 420, buttonMinPressMs: 0, buttonMaxPressMs: 0});
    await open();
    assert.equal(await hidden(), false);
    assert.deepEqual(await shown(), ['Off', '420 ms', 'Off', 'No limit']);
    await press('touchMinHold', 'ArrowRight', 8);
    await press('touchMaxHold', 'End');
    await press('buttonMinPress', 'End');
    await press('buttonMaxPress', 'Home');   // pushes the minimum down
    await press('buttonMinPress', 'ArrowRight', 5);   // and this the maximum up
    const expected = ['80 ms', 'No limit', '50 ms', '250 ms'];
    assert.deepEqual(await shown(), expected);
    await sync();
    assert.deepEqual(saved(), [80, 0, 50, 250]);
    await open();
    assert.deepEqual(await shown(), expected);
  },

  async 'power memory settings are loaded'() {
    await open();
    assert.deepEqual(await powerMemory(), [[false, 'tv1', 'tv2'], [true, 'amp3', ''],
      [true, 'fan1', 'fan2']]);   // guessed: the remote has none for this one
  },

  async 'and kept after a sync'() {
    await open();
    await showDeviceCommands(0);
    await click('.powerMemoryPanel .switch');
    await choose('.powerMemoryPanel select', 'tv3');
    await sync();
    assert.deepEqual(remote.config.devicePages.find(page => page.deviceId === 'tv').powerTracking,
      {enabled: true, onCommandId: 'tv3', offCommandId: 'tv2'});
    await open();
    assert.deepEqual((await powerMemory()).slice(0, 2), [[true, 'tv3', 'tv2'], [true, 'amp3', '']]);
  },

  async 'Mark ON and Mark OFF correct the remote'() {
    await open();
    assert.deepEqual(await badges(), ['OFF / Mark ON', 'ON / Mark OFF', 'OFF / Mark ON']);
    await showDeviceCommands(2);
    await click('.powerMemoryCorrection button', 4);
    await waitFor('Mark ON', () => remote.poweredOn.includes('fan'));
    await showDeviceCommands(1);
    await click('.powerMemoryCorrection button', 3);
    await waitFor('Mark OFF', () => !remote.poweredOn.includes('amp'));
    const expected = ['OFF / Mark ON', 'OFF / Mark ON', 'ON / Mark OFF'];
    await waitFor('the badges', async () => String(await badges()) === String(expected));
    assert.equal(await syncText(), 'Synchronised');
    await open();
    assert.deepEqual(await badges(), expected);
  },

  async 'a device the remote does not know is not marked'() {
    await open();
    await inPage(() => document.querySelectorAll('.powerMemoryPanel')[3].querySelector('.powerMemoryCorrection button').click());
    await waitFor('the message', () => dialogs.length);
    assert.match(dialogs[0], /EXTRA1 as on: Sync first/);
    assert.equal(await inPage(() => document.querySelectorAll('.powerStateBadge')[3].textContent), 'OFF');
  },

  async 'opening an activity in WebConfig does not change what is on'() {
    await open();
    await click('[data-open-activity]');
    await waitFor('the message', () => inPage(() => document.getElementById('powerMemoryToast').classList.contains('show')));
    assert.deepEqual(await badges(), ['OFF / Mark ON', 'ON / Mark OFF', 'OFF / Mark ON']);
    assert(!remote.posts.includes('/api/devices/power'));
  },

  async 'Home Assistant entities can be the commands of one device'() {
    await open();
    await openHaWizard(0, 1);
    await inPage(() => { document.getElementById('haTargetName').value = 'Scripts'; });
    await click('#deviceWizardPrimaryBtn');
    await sync();
    const scripts = ['Movie night: script.turn_on script.movie', 'Power Off: script.turn_on script.off'];
    assert.deepEqual(haDevices(), [['Scripts', ...scripts]]);
    const {id, commands} = remote.config.devices.at(-1);
    const page = () => remote.config.devicePages.find(page => page.deviceId === id);
    assert.equal(page().powerTracking.enabled, false);

    // "Add command" on that device adds more, also to a page that was arranged before.
    page().items = [{type: 'button', name: 'Movie night', deviceId: id, commandId: commands[0].id, slot: 0}];
    remote.posts = [];
    await open();
    await addCommandTo('Scripts');
    await discoverEntities(0, 2);
    assert.equal(await inPage(() => document.getElementById('haTargetSelect').value), id);
    await click('#deviceWizardPrimaryBtn');
    await sync();
    assert.deepEqual(haDevices(), [['Scripts', ...scripts, 'Desk On: homeassistant.turn_on light.desk',
      'Desk Off: homeassistant.turn_off light.desk']]);
    assert.deepEqual(page().items.map(item => item.name), ['Movie night', 'Desk On', 'Desk Off']);
  },

  async 'or a device each'() {
    await open();
    await openHaWizard(0, 2);
    await choose('#haTargetSelect', 'each');
    await click('#deviceWizardPrimaryBtn');
    await sync();
    assert.deepEqual(haDevices(), [['Movie night', 'Activate: script.turn_on script.movie'],
      ['Desk', 'On: homeassistant.turn_on light.desk', 'Off: homeassistant.turn_off light.desk']]);
  },

  async 'the Home Assistant list can be filtered'() {
    await open();
    await openHaWizard(2);
    const shown = () => inPage(() => [...document.querySelectorAll('#haEntityList label')]
      .filter(row => row.offsetWidth).map(row => row.querySelector('strong').textContent));
    const button = () => inPage(() => document.getElementById('deviceWizardPrimaryBtn').textContent);
    const empty = () => inPage(() => !!document.getElementById('haFilterEmpty').offsetWidth);
    await typeInto('#haFilter', 'SCRIPT');
    assert.deepEqual(await shown(), ['Movie night', 'Power Off']);
    await typeInto('#haFilter', 'night script');
    assert.deepEqual(await shown(), ['Movie night']);
    await typeInto('#haFilter', 'nothing');
    assert.deepEqual([await shown(), await empty()], [[], true]);
    await typeInto('#haFilter', 'movie');
    assert.equal(await empty(), false);
    await click('#haEntityList input', 0);
    assert.equal(await button(), 'Add 2 entities');   // with the hidden one
    await click('#deviceWizardPrimaryBtn');
    await sync();
    assert.deepEqual(haDevices().map(device => device.map(text => text.split(':')[0])),
      [['Home Assistant', 'Movie night', 'Desk On', 'Desk Off']]);
    await openHaWizard();
    assert.deepEqual([await shown(), await button()], [['Movie night', 'Power Off', 'Desk'], 'Add selected entities']);
  },

  async 'the same Home Assistant entity is not added twice'() {
    await open();
    await openHaWizard(0);
    await click('#deviceWizardPrimaryBtn');
    const status = () => inPage(() => document.getElementById('haWizardStatus').textContent);
    await addCommandTo('Home Assistant');
    await discoverEntities(0);
    await click('#deviceWizardPrimaryBtn');
    assert.match(await status(), /already has those commands/);
    await choose('#haTargetSelect', 'each');
    await click('#deviceWizardPrimaryBtn');
    assert.match(await status(), /already been added/);
    await click('#deviceWizardCancelBtn');
    await sync();
    assert.deepEqual(haDevices(), [['Home Assistant', 'Movie night: script.turn_on script.movie']]);
  },

  async 'a device holds no more than 200 commands'() {
    remote.config.devices.push({id: 'full', name: 'Full', transport: 'homeassistant', type: 'Home Assistant',
      protocol: 'Home Assistant API', commands: Array.from({length: 199}, (_, index) => ({id: 'c' + index, name: 'C' + index,
        homeAssistant: {entityId: 'script.c' + index, service: 'script.turn_on'}}))});
    await open();
    await addCommandTo('Full');
    await discoverEntities(2);
    await click('#deviceWizardPrimaryBtn');
    assert.match(await inPage(() => document.getElementById('haWizardStatus').textContent), /200 commands/);
    await click('#haEntityList input', 2);
    await click('#haEntityList input', 0);
    await click('#deviceWizardPrimaryBtn');
    await sync();
    assert.equal(remote.config.devices.at(-1).commands.length, 200);
  },

  async 'Add command keeps the commands of every kind of device'() {
    const kinds = {
      mqtt: {mqtt: {topic: 'shed/light', payload: 'ON', stateTopic: 'shed/state', onValue: 'ON', qos: 0, retain: true}},
      homebridge: {homebridge: {accessoryId: 'x1', characteristicType: 'On', operation: 'toggle'}},
      bluetooth: {hid: {report: 'consumer', usage: 233}},
      ir: {ir: {type: 'parsed', protocol: 'NEC', address: '04', command: '08'}}
    };
    const macro = remote.config.macros[0];
    for (const [kind, command] of Object.entries(kinds)) {
      const id = 'my_' + kind;
      remote.config.devices.push({id, name: 'My ' + kind, transport: kind, type: 'Test', protocol: kind, source: 'Test',
        commands: [{id: id + '1', name: 'First', ...command}, {id: id + '2', name: 'Second', ...command}]});
      remote.config.devicePages.push({deviceId: id, name: 'My ' + kind, smartBindingsApplied: true,
        powerTracking: {enabled: true, onCommandId: id + '1', offCommandId: id + '2'},
        physicalBindings: {OK: {type: 'command', deviceId: id, commandId: id + '1', label: 'First'}},
        items: [{type: 'button', name: 'First', deviceId: id, commandId: id + '1', slot: 0}]});
      macro.steps.push({type: 'command', deviceId: id, commandId: id + '1', commandName: 'First'});
    }
    const before = structuredClone(remote.config);
    await open();
    for (const kind of Object.keys(kinds)) {
      await addCommandTo('My ' + kind);
      await click('#cancelLearnDeviceBtn');
    }
    assert.equal(await syncText(), 'Synchronised');   // Cancel changes nothing
    for (const kind of Object.keys(kinds)) {
      await addCommandTo('My ' + kind);
      await learn('Extra');
      await click('#finishLearnDeviceBtn');
    }
    await sync();
    for (const [kind, command] of Object.entries(kinds)) {
      const id = 'my_' + kind;
      const find = (list, key) => list.find(entry => entry[key] === id);
      const {commands, ...device} = find(remote.config.devices, 'id');
      const {commands: old, ...oldDevice} = find(before.devices, 'id');
      for (const key of Object.keys(oldDevice)) assert.deepEqual(device[key], oldDevice[key], kind + ' ' + key);
      assert.deepEqual(commands.slice(0, 2), old, kind);
      assert.equal(commands[2].name, 'Extra');
      assert.equal(commands[2].ir.type, 'raw');
      const page = find(remote.config.devicePages, 'deviceId'), oldPage = find(before.devicePages, 'deviceId');
      assert.deepEqual(page.powerTracking, oldPage.powerTracking);
      assert.deepEqual(page.physicalBindings, oldPage.physicalBindings);
      assert.deepEqual(page.items.map(item => item.commandId), [id + '1', commands[2].id]);
      assert(remote.config.macros[0].steps.some(step => step.deviceId === id && step.commandId === id + '1'));
    }
  },

  async 'the learn dialog renames a device and its commands everywhere'() {
    await open();
    await addCommandTo('AMP');
    await typeInto('#learnDeviceName', 'Amplifier');
    await inPage(() => { window.prompt = () => 'Source'; });
    await click('.learnedCodeItem:nth-child(3) button');
    await click('#finishLearnDeviceBtn');
    await sync();
    const amp = remote.config.devices.find(device => device.id === 'amp');
    assert.deepEqual([amp.name, amp.commands[2].name], ['Amplifier', 'Source']);
    assert.equal(remote.config.devicePages.find(page => page.deviceId === 'amp').name, 'Amplifier');
    assert.equal(remote.config.macros[0].steps[0].commandName, 'Source');
  },

  async 'a new device can still be learned'() {
    await open();
    await showTab('devices');
    await click('#addDeviceBtn');
    await click('[data-device-wizard-choice="learn-ir"]');
    await typeInto('#learnDeviceName', 'Radio');
    await learn('Play');
    await click('#finishLearnDeviceBtn');
    await sync();
    const radio = remote.config.devices.at(-1);
    assert.deepEqual([radio.name, radio.transport, radio.learned, radio.commands.map(command => command.name)],
      ['Radio', 'ir', true, ['Play']]);
  },

  async 'older firmware shows no power state'() {
    remote.poweredOn = null;
    await open();
    assert.deepEqual(await badges(), ['--', '--', '--']);
  }
};

// The table for automatic button assignment is in WebConfig and in the firmware.
function testButtonTables() {
  const source = html.toString().replaceAll('\r\n', '\n');
  const start = source.indexOf('var smartPhysicalBindingRules=[');
  const rules = new Function(source.slice(start, source.indexOf('];', start) + 2) + 'return smartPhysicalBindingRules;')();
  const firmware = ['physical_buttons', 'smart_bindings'].map(name =>
    fs.readFileSync(path.join(__dirname, `../remote/pio_src/input/${name}.cpp`), 'utf8')).join('\n');
  const part = (from, to) => firmware.slice(firmware.indexOf(from), firmware.indexOf(to, firmware.indexOf(from)));
  const buttons = [...part('*PHYSICAL_BUTTON_NAMES[', '};').matchAll(/"([^"]+)"/g)].map(match => match[1]);
  const aliases = [...part('SMART_BINDING_ALIASES[] = {', '\n};').matchAll(/\{(\d+), "(\w+)", (\d+)\}/g)];
  const table = buttons.map((button, index) => [button,
    aliases.filter(match => +match[1] === index).sort((a, b) => b[3] - a[3]).map(match => match[2])]);
  assert.equal(buttons.length, 24);
  assert.deepEqual(rules.map(rule => [rule.button, rule.aliases]), table);
}

async function main() {
  let failed = 0;
  const run = async (name, test) => {
    try {
      await test();
      console.log('PASS', name);
    } catch (error) {
      failed++;
      console.log('FAIL', name + '\n    ' + error.message.replaceAll('\n', '\n    '));
    }
  };
  await run('buttons are assigned automatically by the same names as in the firmware', testButtonTables);
  try {
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    address = `http://127.0.0.1:${server.address().port}/`;
    await startBrowser();
    for (const [name, test] of Object.entries(tests).filter((_, index) => index % parts === part - 1)) {
      newRemote();
      dialogs = [];
      pageErrors = [];
      await run(name, async () => { await test(); assert.deepEqual(pageErrors, []); });
    }
  } finally {
    if (socket && socket.readyState === 1) await Promise.race([send('Browser.close').catch(() => {}), sleep(3000)]);
    if (browser) browser.kill();
    server.closeAllConnections();
    server.close();
    await sleep(500);
    try { fs.rmSync(profile, {recursive: true, force: true, maxRetries: 10, retryDelay: 200}); } catch { /* the system clears it */ }
  }
  console.log(failed + ' failed');
  return failed ? 1 : 0;
}
main().then(code => process.exit(code), error => { console.error(error.message); process.exit(1); });
