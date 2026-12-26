// Opens WebConfig in a hidden browser, against a pretend remote, and clicks through it.
// Needs Node.js 22 and Edge, Chrome or Chromium; BROWSER can hold the path of another one. Run with
// node src/webconfig/test-webconfig-browser.cjs src/webconfig/WebConfig.html
const fs = require('node:fs');
const http = require('node:http');
const os = require('node:os');
const path = require('node:path');
const assert = require('node:assert/strict');
const {spawn} = require('node:child_process');
const html = fs.readFileSync(process.argv[2]);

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
      activities: [{id: 'a1', name: 'Watch', pageItems: [], physicalBindings: {}, steps: [
        {type: 'command', deviceId: 'amp', commandId: 'amp3', commandName: 'Input'},
        {type: 'command', deviceId: 'fan', commandId: 'fan1', commandName: 'Power'}]}],
      macros: [{id: 'm1', name: 'Louder', steps: [{type: 'command', deviceId: 'tv', commandId: 'tv3', commandName: 'Input'}]}],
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
async function open(width = 1280, height = 900) {
  await send('Emulation.setDeviceMetricsOverride', {width, height, deviceScaleFactor: 1, mobile: false});
  await send('Page.navigate', {url: 'about:blank'});
  await send('Page.navigate', {url: address});
  await waitFor('WebConfig to load', () => inPage(() =>
    document.querySelectorAll('.powerMemoryPanel').length === 15 &&
    !!document.querySelector('[data-open-activity]') &&
    document.getElementById('syncStatusText').textContent === 'Synchronised'));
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
const powerButton = '[data-physical-button="Power"]';

// ---- The tests.
const tests = {
  async 'a click opens an activity'() {
    await open();
    await click('[data-open-activity]');
    await waitFor('the activity', () => inPage(() =>
      document.querySelector('[data-page-dots]').getAttribute('aria-label') === 'Page 3 of 3'));
  },

  async 'the Power button can be All Off, and keeps it'() {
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
    assert.match(await inPage(selector => document.querySelector(selector).title, powerButton), /All Off/);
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
  const firmware = fs.readFileSync(path.join(__dirname, '../remote/OpenRemote_1.0.ino'), 'utf8');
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
    for (const [name, test] of Object.entries(tests)) {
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
