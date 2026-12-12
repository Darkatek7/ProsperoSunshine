// SPDX-License-Identifier: GPL-3.0-only
// The web page's translations (src/web/page/i18n.js): node --test tests/web_i18n_test.mjs. No packages; the DOM here is
// only what i18n.js touches.
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import test from 'node:test';
import vm from 'node:vm';

const read = (path) => readFileSync(new URL(`../${path}`, import.meta.url), 'utf8');
const source = read('src/web/page/i18n.js');

// --- The stand-in DOM. ------------------------------------------------------------------------------------------------
let queue = [];
class Text {
  nodeType = 3;
  parentElement = null;
  #data;
  constructor(data) { this.#data = data; }
  get data() { return this.#data; }
  set data(value) { this.#data = value; queue.push({ type: 'characterData', target: this, addedNodes: [] }); }
}
class Element {
  nodeType = 1;
  parentElement = null;
  childNodes = [];
  #attributes = new Map();
  constructor(tag) { this.tagName = tag.toUpperCase(); }
  get id() { return this.getAttribute('id') ?? ''; }
  get classList() { return { contains: (name) => (this.getAttribute('class') ?? '').split(' ').includes(name) }; }
  get firstChild() { return this.childNodes[0] ?? null; }
  get previousElementSibling() {
    const siblings = this.parentElement?.childNodes ?? [];
    return siblings.slice(0, siblings.indexOf(this)).filter((n) => n.nodeType === 1).at(-1) ?? null;
  }
  get textContent() { return this.childNodes.map((n) => (n.nodeType === 3 ? n.data : n.textContent)).join(''); }
  set textContent(value) { this.childNodes = []; this.append(String(value)); }
  get value() { return this.current ?? this.getAttribute('value') ?? ''; }
  set value(v) { this.current = v; }
  getAttribute(name) { return this.#attributes.get(name) ?? null; }
  hasAttribute(name) { return this.#attributes.has(name); }
  setAttribute(name, value) {
    this.#attributes.set(name, String(value));
    queue.push({ type: 'attributes', target: this, attributeName: name, addedNodes: [] });
  }
  append(...children) {
    const added = children.map((c) => (typeof c === 'string' ? new Text(c) : c));
    for (const child of added) { child.parentElement = this; this.childNodes.push(child); }
    queue.push({ type: 'childList', target: this, addedNodes: added });
  }
  find(id) {
    if (this.id === id) return this;
    for (const c of this.childNodes) if (c.nodeType === 1) { const found = c.find(id); if (found) return found; }
    return null;
  }
}
const h = (tag, attributes = {}, ...children) => {
  const node = new Element(tag);
  for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
  if (children.length) node.append(...children);
  return node;
};

function load({ languages = ['en-US'], stored = null, broken = false, children = [] } = {}) {
  queue = [];
  const body = h('body', {}, h('select', { id: 'language', 'aria-label': 'Language' },
    h('option', { value: 'auto' }, 'Auto'), h('option', { value: 'de' }, 'Deutsch'),
    h('option', { value: 'zh-CN' }, '简体中文'), h('option', { value: 'en' }, 'English')), ...children);
  const listeners = {};
  const store = new Map(stored ? [['prospero-language', stored]] : []);
  let observer = null;
  const asked = [];
  const window = {
    MutationObserver: class { constructor(callback) { observer = callback; } observe() {} },
    localStorage: {
      getItem: (k) => { if (broken) throw new Error('blocked'); return store.get(k) ?? null; },
      setItem: (k, v) => { if (broken) throw new Error('blocked'); store.set(k, v); },
      removeItem: (k) => { if (broken) throw new Error('blocked'); store.delete(k); },
    },
    addEventListener: (name, f) => { listeners[name] = f; },
    confirm: (message) => { asked.push([message]); return true; },
    prompt: (message, value) => { asked.push([message, value]); return value; },
  };
  const document = {
    body,
    documentElement: { lang: 'en' },
    getElementById: (id) => body.find(id),
    addEventListener: (name, f) => { listeners[name] = f; },
  };
  const navigator = { languages };
  queue = [];
  vm.runInNewContext(source, { window, document, navigator });
  // Delivers what was changed, as the browser does between tasks. Writing must settle: a loop would hang the page.
  const flush = () => {
    for (let round = 0; queue.length; round++) {
      assert.ok(round < 5, 'the translations keep rewriting each other');
      const batch = queue;
      queue = [];
      observer(batch);
    }
  };
  flush();
  const set = (language) => { window.prosperoI18n.setLanguage(language); flush(); };
  return { window, document, body, flush, set, store, asked, listeners, navigator };
}

const api = load().window.prosperoI18n;
const to = (text, language) => api.translate(text, language);

// --- The dictionary against the sources. ------------------------------------------------------------------------------
const unquote = (code) => code
  .replace(/'\s*\+\s*'/g, '').replace(/"\s*\n\s*"/g, '').replace(/\\(['"])/g, '$1').replace(/\s+/g, ' ');
const sources = ['src/web/page/index.html', 'src/web/page/app.js', 'src/web/web_server.cpp', 'src/web/web_settings.hpp',
  'src/web/stream_health.hpp', 'app/src/psapp/conf.cpp', 'app/src/psapp/settings_layout.cpp', 'app/src/psapp/experimental_list.h']
  .map((path) => unquote(read(path))).join('\n');

test('the page scripts compile as one file', () => {
  const others = ['dashboard.js', 'app.js'].filter((name) => existsSync(new URL(`../src/web/page/${name}`, import.meta.url)));
  assert.doesNotThrow(() => new vm.Script([source, ...others.map((name) => read(`src/web/page/${name}`))].join('\n')));
});

test('every entry is English the page or the host says, once, in all three languages', () => {
  // Said by the browser, or put together from several literals.
  const elsewhere = new Set(['Failed to fetch', "Follow the output's size (default)",
    'Many lost frames: the device keeps asking for a new picture, so the host keeps sending keyframes. A lower resolution or bitrate helps. The host also sends far more video than was asked for.']);
  const seen = new Set();
  for (const [en, de, zh] of api.strings) {
    assert.ok(en && de && zh, en);
    assert.ok(!seen.has(en), `twice: ${en}`);
    seen.add(en);
    if (!elsewhere.has(en)) assert.ok(sources.includes(en), `not found in the sources: ${en}`);
  }
});

test('all of index.html has a translation', () => {
  const keys = new Set(api.strings.map(([en]) => en));
  const same = /^(ProsperoSunshine|English|Deutsch|简体中文|sunshine\.log|host_diag\.log|…|—|LAN|720p|1080i|1080p|1440p|2160p)$/;
  const html = read('src/web/page/index.html').replace(/<!--[\s\S]*?-->/g, '');
  const found = [...html.matchAll(/(?:aria-label|title|placeholder)="([^"]*)"/g)].map((m) => m[1]);
  found.push(...html.split(/<[^>]*>/));
  for (const raw of found) {
    const text = raw.replace(/\s+/g, ' ').trim();
    if (text && !same.test(text)) assert.ok(keys.has(text), `not translated: ${text}`);
  }
});

test('every setting and its help, as the host words them, has a translation', () => {
  const keys = new Set(api.strings.map(([en]) => en));
  const conf = read('app/src/psapp/conf.cpp').replace(/"\s*\n\s*"/g, '');
  const options = [...conf.matchAll(/I::\w+,\s*"\w+",\s*"([^"]+)",\s*"([^"]+)"/g)];
  assert.ok(options.length >= 18);
  for (const [, label, help] of options) for (const text of [label, help]) assert.ok(keys.has(text), `not translated: ${text}`);
  const experimental = unquote(read('app/src/psapp/experimental_list.h').replace(/\\\n/g, '\n'));
  for (const row of experimental.matchAll(/X\((?:HEVC|HDR|LARGE|BITRATE|SMALL), "\w+", "\w+", "[^"]+", "([^"]+)", "([^"]+)"/g)) {
    for (const text of [row[1], row[2]]) assert.ok(keys.has(text), `not translated: ${text}`);
  }
});

// --- Sentences with the host's or the player's words in them. ---------------------------------------------------------
// Each is built as app.js builds it; NAME must come through untouched.
const NAME = 'Settings';  // a device that is named like a word of the page
const sentences = [
  `Error: wrong user name or password`, 'Too many failed logins. Try again in 30 s.', '1 h 5 min', 'today 14:05',
  'Default: Off', 'Default (network name)', 'Default: 20 %', 'Log level:', 'Ping timeout (ms) must be between 500 and 60000',
  'ProsperoSunshine 0.9.0 · firmware 13.00', `running to ${NAME}`, `${NAME} is waiting for a PIN.`, `Deny: ${NAME}`,
  `End stream: ${NAME}`, '2 pads', 'sending 900 kbps (low)', '40 % of the 20000 kbps asked for. A still picture needs less, so a low share there is no fault.',
  '· 95 ms (high)', 'Show all 20', '18000 kbps sent on average', 'round trip 12 ms', 'peak ping 157 ms', 'capture interruptions 0', '20000 kbps asked',
  'Asked for a new picture 12 times, about 4.0 a minute; 3 frames reported lost (often)', 'Asked for a new picture 1 time',
  '2 of 3 ports forwarded by 192.0.2.1 (internet side 100.64.0.1); UDP 47998, 47999 and 48000 go to 192.0.2.9, another device: turn UPnP off there or change Base port. 100.64.0.1 is private: a router or your provider in front must forward the ports to 192.0.2.1',
  'The device asked for a new picture 9 times in the last 30 s (in 5 of 14 checks). The host sent 50000 kbit/s on average over the last 30 s; the stream asked for 20000 kbit/s.',
  `${NAME}'s controller`, `${NAME}'s controller is still on the console as ${NAME}, although ${NAME} no longer streams. While it is on the console, a game may ignore a controller at the console that plays as ${NAME}.`,
  `${NAME}'s controller plays as ${NAME} and has had no input for 12 min.`,
  `${NAME}'s controller reaches no one: its profile was taken from it or signed out on the console. Release the controller, and its next button press joins again.`,
  `Input waits: no game in front, and ${NAME} can't use the console's menus.`,
  `its controller is passed to ${NAME}, who plays as ${NAME}. Tap Up+Square to take it back.`,
  `The console moved a controller from ${NAME} to ${NAME}.`, `passed by ${NAME}`, `idle 12 min (long)`, '· signs out in 30 s',
  'Signed in by the host · signs out soon', '2 controllers at the console', 'Not signed in (3):', `asks for ${NAME}'s controller.`,
  '40 s left to answer.', `plays for ${NAME}.`, '2 playing · 1 input held back · 1 watching',
  `2 streams · 1 playing · 1 watching`, `· ${NAME} in front on the console`, '1 problem with controllers', '1920×1080 at 60 fps',
  `Standard packets · since 14:00 (5 min)`, 'ping 95 ms · high', 'min 1 · avg 2 · max 3 ms', '· last 5 min',
  'Ping over the last 5 min: min 1 · avg 2 · max 3 ms; asked for a new picture 2 times (in 2 of 150 readings).',
  `Take ${NAME}'s controller off the console? Its stream goes on, and the controller comes back at its next button press.`,
  `${NAME}'s controller is off the console. It comes back at its next button press.`, `${NAME} has the controller now.`,
  'last mode 1920x1080x60', `Profiles: ${NAME} (menus), ${NAME}`, 'Profiles: can choose any profile on the console',
  `Profiles of ${NAME}`, `${NAME} is paired`, `Rename: ${NAME}`, `Unpair: ${NAME}`, `Its first controller plays as ${NAME}. A further controller doesn't join.`,
  `PS, Create and "PS5 Screen" for ${NAME}. Every other profile only plays games.`,
  `End the stream to ${NAME}? The game and other streams go on.`, `Deny the pairing request from ${NAME}?`,
  `Unpair ${NAME}? A running stream of it ends, and it has to pair again with a PIN to stream.`,
  `Trust ${NAME}? It keeps playing as any profile on the console, yours included. Devices shows it as Trusted, the risky setup notice leaves it out, and it sees the apps hidden in Apps.`,
  `${NAME} is trusted.`, `${NAME} is no longer trusted.`, `${NAME} follows the output's size.`,
  `Risky setup: ${NAME} can play as any profile on this console, with its games and saves.`,
  `Risky setup: 2 paired devices can play as any profile on this console, with its games and saves (${NAME}, ${NAME}).`,
  `2 devices can play as any profile on this console (${NAME}). Choose their profiles to limit them, or tap a badge to trust that device.`,
  'Stop warning about these 2 devices here? They can still play as any profile on the console, with its games and saves, and Devices still marks them Risky. A device that becomes risky later is warned about again.',
  `Show to all: ${NAME}`, `Hide: ${NAME}`, 'CUSA00001, not installed any more', 'Default profile: Standard. Keys by game: on. Both are in',
  "keyboard_profiles.txt has 2 lines the host can't read; sunshine.log names them.", `Keyboard profile for ${NAME}`,
  'Automatic: Driving (title map)', `${NAME} (your own)`, `${NAME} plays with Shooter on a keyboard.`, `Every device sees ${NAME} again.`,
  'For what is untested on Firmware 12.00. Off by default; what fails turns itself off.', 'Nothing to switch on this firmware: all of this is verified there.',
  'Verified on Firmware 13.00: it is there without a switch, and this switch changes nothing.', '5 of 90 lines shown', '90 lines',
];

test('sentences are translated, and a name in one is carried over', () => {
  for (const en of sentences) {
    for (const language of ['de', 'zh-CN']) {
      const out = to(en, language);
      // German words these the same.
      if (language === 'zh-CN' || !['1 h 5 min'].includes(en)) assert.notEqual(out, en, `${language}: ${en}`);
      assert.doesNotMatch(out, /\{[~@]?\d\}|undefined|null/, out);
      assert.equal(out.split(NAME).length, en.split(NAME).length, `${language} lost a name: ${out}`);
    }
  }
});

test('what is not ours stays, and spaces around a text are kept', () => {
  for (const text of ['My PC', 'Astro Bot', 'CUSA00001', '192.0.2.2', 'x'.repeat(5000), 'Name: value', 'foo · bar', '']) {
    assert.equal(to(text, 'de'), text);
    assert.equal(to(text, 'zh-CN'), text);
  }
  assert.equal(to('User name ', 'de'), 'Benutzername ');
  assert.equal(to('\n      Close\n    ', 'de'), '\n      Schließen\n    ');
  assert.equal(to('Sign   in\n to', 'de'), 'Sign   in\n to');
  assert.equal(to('Close', 'en'), 'Close');
});

test('the browser\'s language, and only Simplified Chinese as Chinese', () => {
  const cases = [[['de-AT'], 'de'], [['fr', 'de'], 'de'], [['zh-CN'], 'zh-CN'], [['zh'], 'zh-CN'], [['zh-Hans-HK'], 'zh-CN'],
    [['zh-SG'], 'zh-CN'], [['zh-TW'], 'en'], [['zh-Hant'], 'en'], [['zh-HK', 'zh-CN'], 'zh-CN'], [['en-GB', 'de'], 'en'], [[], 'en']];
  for (const [languages, expected] of cases) assert.equal(api.preferred(languages), expected, languages.join());
});

// --- The page. --------------------------------------------------------------------------------------------------------
function page() {
  const name = 'Settings';
  const nodes = {
    button: h('button', { id: 'button', value: 'end', 'aria-label': `End stream: ${name}`, title: 'Show this device in Devices' }, 'End stream'),
    title: h('div', { class: 'title' }, name),
    unknown: h('div', { class: 'title' }, 'Unknown device'),
    setting: h('section', { id: 'settings' }, h('label', { class: 'title' }, 'Host name')),
    log: h('pre', { id: 'log', 'aria-label': 'Log text' }, 'Error: Settings'),
    host: h('h1', { id: 'host-name' }, name),
    chip: h('li', { class: 'chip' }, h('span', {}, 'On')),
    who: h('span', { class: 'who' }, h('span', {}, 'profile 3')),
    holder: h('div', { class: 'holder' }, h('button', { class: 'link' }, 'Internet'), h('span', {}, 'no input yet')),
    status: h('dl', { id: 'status' }, h('dt', {}, 'App'), h('dd', {}, 'Settings'), h('dt', {}, 'UPnP'), h('dd', {}, 'looking for the router')),
    trusted: h('p', { id: 'apps-trusted' }, 'Trusted, sees every app: ', h('button', {}, name), h('button', {}, 'Devices')),
    profiles: h('div', { id: 'profiles-list' }, h('label', {}, h('input', { value: 'On' }), h('span', {}, 'On'))),
    bare: h('option', {}, 'Off'),
    choice: h('select', {}, h('option', { value: '0' }, 'Off')),
    markup: h('p', {}, '<b>Settings</b>'),
  };
  return { nodes, ...load({ children: Object.values(nodes) }) };
}
const texts = (nodes) => Object.fromEntries(Object.entries(nodes).map(([k, n]) => [k, n.textContent]));

test('the page goes through the languages and back, and names, the log and values stay', () => {
  const { nodes, body, set, document } = page();
  const english = texts(nodes);

  set('de');
  assert.equal(document.documentElement.lang, 'de');
  assert.equal(nodes.button.textContent, 'Stream beenden');
  assert.equal(nodes.button.getAttribute('aria-label'), 'Stream beenden: Settings');
  assert.equal(nodes.button.getAttribute('title'), 'Dieses Gerät unter Geräte anzeigen');
  assert.equal(nodes.button.getAttribute('value'), 'end');
  assert.equal(nodes.title.textContent, 'Settings');
  assert.equal(nodes.unknown.textContent, 'Unbekanntes Gerät');
  assert.equal(nodes.setting.textContent, 'Hostname');
  assert.equal(nodes.log.textContent, 'Error: Settings');
  assert.equal(nodes.log.getAttribute('aria-label'), 'Protokolltext');
  assert.equal(nodes.host.textContent, 'Settings');
  assert.equal(nodes.chip.textContent, 'On');
  assert.equal(nodes.who.textContent, 'Profil 3');
  assert.equal(nodes.holder.textContent, 'Internetnoch keine Eingabe');
  assert.equal(nodes.status.textContent, 'AppSettingsUPnPRouter wird gesucht');
  assert.equal(nodes.trusted.textContent, 'Vertrauenswürdig, sieht alle Apps: SettingsGeräte');
  assert.equal(nodes.profiles.textContent, 'On');
  assert.equal(nodes.profiles.childNodes[0].childNodes[0].value, 'On');
  assert.equal(nodes.bare.textContent, 'Off');
  assert.equal(nodes.choice.textContent, 'Aus');
  assert.equal(nodes.markup.textContent, '<b>Settings</b>');
  const [auto, german, chinese] = body.childNodes[0].childNodes;
  assert.deepEqual([auto.textContent, german.textContent, chinese.textContent], ['Automatisch', 'Deutsch', '简体中文']);

  set('zh-CN');
  assert.equal(document.documentElement.lang, 'zh-CN');
  assert.equal(nodes.button.textContent, '结束串流');
  assert.equal(nodes.button.getAttribute('aria-label'), '结束串流：Settings');
  assert.equal(nodes.trusted.textContent, '受信任，可见所有应用： Settings设备'.replace(' ', ' '));
  assert.equal(nodes.title.textContent, 'Settings');

  set('en');
  assert.deepEqual(texts(nodes), english);
  assert.equal(nodes.button.getAttribute('aria-label'), 'End stream: Settings');
});

test('what the page writes later is translated, also over an earlier translation', () => {
  const { window, body, set, flush } = load({ languages: ['de-DE'] });
  const line = h('p', {}, '1 playing · 0 watching');
  body.append(line);
  flush();
  assert.equal(line.textContent, '1 spielen · 0 schauen zu');
  const node = line.childNodes[0];
  for (let poll = 0; poll < 3; poll++) {  // app.js's morph puts the English back at every poll
    node.data = '2 playing · 0 watching';
    flush();
    assert.equal(node.data, '2 spielen · 0 schauen zu');
  }
  node.data = 'Astro Bot';
  flush();
  set('zh-CN');
  assert.equal(node.data, 'Astro Bot');
  assert.equal(window.prosperoI18n.language, 'zh-CN');
});

test('tr() follows the language, and so does text made with it', () => {
  const { window, body, set, flush } = load({ languages: ['de'] });
  assert.equal(window.tr('Close'), 'Schließen');
  assert.equal(window.tr('not in the list'), 'not in the list');
  const node = h('button', { title: window.tr('Refresh') }, window.tr('Close'));
  body.append(node);
  flush();
  set('zh-CN');
  assert.equal(node.textContent, '关闭');
  assert.equal(node.getAttribute('title'), '刷新');
  set('en');
  assert.equal(node.textContent, 'Close');
});

test('confirm() and prompt() ask in the language, with the name as it is', () => {
  const { window, asked, set } = load();
  set('de');
  window.confirm('Saved. The host reads its settings when it starts, except those under Controller, which apply within seconds.\n\nRestart the host now to apply the others? Running streams end.');
  assert.match(asked[0][0], /^Gespeichert\. .+\n\nHost jetzt neu starten/);
  assert.equal(window.prompt('New name for this device:', 'Settings'), 'Settings');
  assert.deepEqual(asked[1], ['Neuer Name für dieses Gerät:', 'Settings']);
});

test('the choice is remembered; auto follows the browser; blocked storage does no harm', () => {
  const first = load({ languages: ['de'] });
  assert.equal(first.window.prosperoI18n.language, 'de');
  assert.equal(first.body.find('language').value, 'auto');
  first.listeners.change({ target: { id: 'language', value: 'zh-CN' } });
  assert.equal(first.store.get('prospero-language'), 'zh-CN');
  first.listeners.change({ target: { id: 'language', value: 'auto' } });
  assert.equal(first.store.has('prospero-language'), false);
  first.navigator.languages = ['zh-CN'];
  first.listeners.languagechange();
  assert.equal(first.window.prosperoI18n.language, 'zh-CN');

  const again = load({ languages: ['de'], stored: 'en' });
  assert.equal(again.window.prosperoI18n.language, 'en');
  assert.equal(again.body.find('language').value, 'en');

  const blocked = load({ languages: ['de'], broken: true });
  blocked.set('zh-CN');
  assert.equal(blocked.window.prosperoI18n.language, 'zh-CN');
});
