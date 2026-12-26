// Tests which settings WebConfig sends when it synchronises. Run with
// node src/webconfig/test-webconfig-sync.cjs src/webconfig/WebConfig.html
const fs = require('node:fs');
const assert = require('node:assert/strict');
const html = fs.readFileSync(process.argv[2], 'utf8').replaceAll('\r\n', '\n');
const start = html.indexOf('  function currentRemoteSettings(){');
const end = html.indexOf('\n  function ', start);
assert(start >= 0 && end > start);
const source = html.slice(start, end);

// Runs the function with the given page state. Everything else on the page is
// undefined, as if its element did not exist.
function settingsSent(page) {
  const scope = new Proxy({
    document: {getElementById: () => null}, window: {}, mqttFieldValue: () => '', ...page
  }, {
    has: () => true,
    get: (target, key) => key === Symbol.unscopables ? undefined : key in target ? target[key] : globalThis[key]
  });
  return new Function('scope', `with (scope) { ${source}; return currentRemoteSettings(); }`)(scope);
}
const services = ['mqttEnabled', 'mqttViaDock', 'mqttHost', 'mqttPort', 'mqttClientId',
  'homeAssistantEnabled', 'homeAssistantViaDock', 'homeAssistantUrl'];

let sent = settingsSent({mqttStatusLoaded: false, haStatusLoaded: false});
for (const key of services) assert(!(key in sent), key);
console.log('PASS values that were never loaded are not sent');

sent = settingsSent({mqttStatusLoaded: false, haStatusLoaded: false,
  remoteReportedSettings: {mqttEnabled: true, homeAssistantEnabled: true}});
assert.equal(sent.mqttEnabled, true);
assert.equal(sent.homeAssistantEnabled, true);
console.log('PASS what the remote reported is kept');

sent = settingsSent({mqttStatusLoaded: true, haStatusLoaded: true, mqttFieldValue: id => id});
assert.equal(sent.mqttHost, 'mqttHost');
assert.equal(sent.homeAssistantUrl, 'haUrl');
console.log('PASS loaded values are sent');

sent = settingsSent({remoteReportedSettings: {credentials: {mqttPassword: ''}, espNowDevices: []}});
assert(!('credentials' in sent) && !('espNowDevices' in sent));
console.log('PASS logins and paired docks are never sent');
