// SPDX-License-Identifier: GPL-3.0-only
// The host's web page (src/web/web_server.cpp serves it and the API under /api). Plain JavaScript, no build step.
// Every value from the host goes into the page as text (textContent), never as HTML.
'use strict';

const $ = (id) => document.getElementById(id);
let currentTab = 'overview';
let pollTimer = null;

class HttpError extends Error {
  constructor(status, body) {
    super((body && body.error) || `HTTP ${status}`);
    this.status = status;
    this.body = body;
  }
}

// The header tells the host the request comes from this page: another site can't send it without asking first.
async function api(path, body) {
  const options = { credentials: 'same-origin', headers: { 'X-Prospero': '1' } };
  if (body !== undefined) {
    options.method = 'POST';
    options.headers['Content-Type'] = 'application/json';
    options.body = JSON.stringify(body);
  }
  const response = await fetch(path, options);
  const type = response.headers.get('Content-Type') || '';
  const data = type.includes('json') ? await response.json() : await response.text();
  if (response.status === 401 && path !== '/api/login') {
    showLogin();
    throw new HttpError(401, data);
  }
  if (!response.ok) throw new HttpError(response.status, data);
  return data;
}

function el(tag, props = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) {
    if (key === 'class') node.className = value;
    else if (key === 'text') node.textContent = value;
    else if (key.startsWith('on')) node.addEventListener(key.slice(2), value);
    else node.setAttribute(key, value);
  }
  for (const child of children) if (child != null) node.append(child);
  return node;
}

// What a screen reader says without the focus moving: two regions that are always in the page (a box that only appears is not
// read). An error interrupts, the rest waits its turn. The same text twice in a row is said twice: the region is emptied first.
function announce(text, urgent = false) {
  const region = $(urgent ? 'announce-alert' : 'announce');
  region.textContent = '';
  setTimeout(() => { region.textContent = text; }, 50);
}

const reducedMotion = () => window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches;

let noticeTimer = null;
// Shown at the top of the window, wherever the page is scrolled to; the Close button (or the time) takes it away. An error says
// "Error:", so that its colour is not the only sign.
function notice(text, bad = false, sticky = false) {
  const box = $('notice');
  const shown = bad ? `Error: ${text}` : text;
  $('notice-text').textContent = shown;
  box.classList.toggle('bad', bad);
  box.hidden = false;
  announce(shown, bad);
  clearTimeout(noticeTimer);
  if (!sticky) noticeTimer = setTimeout(() => { box.hidden = true; }, bad ? 8000 : 5000);
}
$('notice-close').addEventListener('click', () => { $('notice').hidden = true; });

function failed(error) {
  if (error instanceof HttpError && error.status === 401) return;
  notice(error.message || String(error), true);
}

// Login.
function showLogin() {
  $('trial').close();
  stopTester();
  stopPolling();
  resetPairing();
  $('app').hidden = true;
  $('login').hidden = false;
  $('login-user').focus();
}

function showApp() {
  $('login').hidden = true;
  $('app').hidden = false;
  selectTab(currentTab);
}

$('login-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  const error = $('login-error');
  error.textContent = '';
  const button = event.submitter || $('login-form').querySelector('button');
  button.disabled = true;
  try {
    await api('/api/login', { user: $('login-user').value, password: $('login-password').value,
      remember: $('login-remember').checked });
    $('login-password').value = '';
    showApp();
    api('/api/session').then((s) => showPending(s.settings_pending), () => {});
  } catch (e) {
    error.textContent = e.body && e.body.wait ? `Too many failed logins. Try again in ${e.body.wait} s.` : e.message;
  } finally {
    button.disabled = false;
  }
});

$('logout').addEventListener('click', async () => {
  try { await api('/api/logout', {}); } catch (e) { /* signed out anyway */ }
  showLogin();
});

// Tabs.
function selectTab(name) {
  if (name !== 'overview') stopTester();
  currentTab = name;
  for (const button of document.querySelectorAll('.tabs button')) {
    const selected = button.dataset.tab === name;
    button.setAttribute('aria-selected', String(selected));
    button.tabIndex = selected ? 0 : -1;  // one stop in the tab order; the arrow keys move between the tabs
  }
  for (const section of document.querySelectorAll('.tab')) section.hidden = section.id !== `tab-${name}`;
  if (name !== 'overview') $('risk').hidden = true;  // the risky setup notice is Overview's; Devices says it per device
  stopPolling();
  if (name === 'overview' || name === 'devices' || name === 'players') startPolling();
  else if (name === 'apps') loadApps();
  else if (name === 'settings') loadSettings();
  else if (name === 'logs') loadLog();
}

const tabButtons = [...document.querySelectorAll('.tabs button')];
for (const button of tabButtons) {
  button.addEventListener('click', () => selectTab(button.dataset.tab));
  button.addEventListener('keydown', (event) => {
    const keys = { ArrowRight: 1, ArrowLeft: -1, Home: 'first', End: 'last' };
    if (!(event.key in keys)) return;
    event.preventDefault();
    const at = tabButtons.indexOf(button), step = keys[event.key];
    const next = step === 'first' ? tabButtons[0] : step === 'last' ? tabButtons.at(-1)
      : tabButtons[(at + step + tabButtons.length) % tabButtons.length];
    selectTab(next.dataset.tab);
    next.focus();
  });
}

function startPolling() {
  refresh();
  pollTimer = setInterval(refresh, 2000);
}

function stopPolling() {
  clearInterval(pollTimer);
  pollTimer = null;
}

// Overview, players and devices: one request gives all three. A call while one runs gets that one's promise, so a caller
// can wait for the page to show a change.
let refreshing = null;
function refresh() {
  if (refreshing) return refreshing;
  if (document.hidden) return Promise.resolve();
  refreshing = refreshNow().finally(() => { refreshing = null; });
  return refreshing;
}

// After a change was posted: a poll already running may have been answered before the change, so it is waited for and a
// new one asked for, which the page then shows. Still never two at once.
async function refreshAfterChange() {
  if (refreshing) await refreshing;
  return refresh();
}

async function refreshNow() {
  try {
    const data = await api('/api/overview');
    renderHost(data.host, data.status);
    updateMonitor(data);
    showPending(data.host.settings_pending);
    renderStatus(data.host, data.status, data.upnp);
    renderPairings(data.pairings);
    renderStreams(data.streams);
    lastDevices = data.devices;
    renderHistory(data.history || [], data.host);
    lastMenus = data.menus ?? null;
    const trusted = data.trusted || [];
    renderRisk(data.devices, trusted, data.risk_ack || []);
    // The names of the profiles a device plays as, or the menus are for: asked for once, they show from the next refresh on.
    if (!consoleUsers && (data.devices.some((d) => d.profiles && !['free', 'none'].includes(d.profiles)) || (lastMenus && lastMenus.length))) {
      loadUsers().catch(() => {});
    }
    renderMenus(lastMenus);
    renderDevices(data.devices, data.streams, trusted, data.host.follow_size_default === true);
    // Players names every profile: once the names are there, it draws again without waiting for the next poll.
    // A profile the names don't have yet (added on the console since) has them asked for again, at most every 30 s.
    if (data.seats && (!consoleUsers || (unknownProfile(data.seats) && Date.now() - usersAskedAt >= 30000))) {
      loadUsers(!!consoleUsers).then(() => { if (lastOverview) renderPlayers(lastOverview); }, () => {});
    }
    renderPlayers(data);
  } catch (e) {
    monitorOffline();
    resetPairing();
    failed(e);
  }
}

function renderHost(host, status) {
  $('host-name').textContent = host.name || 'ProsperoSunshine';
  $('host-facts').textContent = `ProsperoSunshine ${host.version} · firmware ${host.firmware}`;
  document.title = `${host.name || 'ProsperoSunshine'} · ProsperoSunshine`;
}

// One line for the UPnP port mapping (upnp in Settings): off, looking, no router, or which ports the router forwards.
function upnpText(upnp) {
  if (!upnp || upnp.state === 'off') return 'off (Settings)';
  if (upnp.state === 'searching') return 'looking for the router';
  if (upnp.state === 'no_router') return 'no UPnP router answered: forward the ports by hand or turn UPnP on in the router';
  const hop = (h) => {
    const ports = h.ports || [];
    const open = ports.filter((p) => p.outcome === 'open').length;
    // Ports with the same problem in one sentence: "UDP 47998, 47999 and 48000 go to 192.168.1.20, another device".
    const groups = new Map();
    for (const p of ports.filter((p) => p.outcome !== 'open')) {
      const key = `${p.proto}|${p.outcome}|${p.detail}`;
      groups.set(key, [...(groups.get(key) || []), p]);
    }
    const problems = [...groups.values()].map((g) => {
      const numbers = g.map((p) => p.port);
      const list = numbers.length > 1 ? `${numbers.slice(0, -1).join(', ')} and ${numbers.at(-1)}` : `${numbers[0]}`;
      const p = g[0];
      if (p.outcome === 'taken') {
        return `${p.proto} ${list} ${g.length > 1 ? 'go' : 'goes'} to ${p.detail}, another device: turn UPnP off there or change Base port`;
      }
      // 729 ConflictWithOtherMechanisms: the router keeps the port for itself, with nothing mapped on it.
      const hint = /\(729\)/.test(p.detail || '') ? ', the router keeps it for itself: change Base port' : '';
      return `${p.proto} ${list} ${p.outcome}${p.detail ? `: ${p.detail}` : ''}${hint}`;
    });
    let text = `${open} of ${ports.length} ports forwarded by ${h.router}${h.external ? ` (internet side ${h.external})` : ''}`;
    if (problems.length) text += `; ${problems.join('; ')}`;
    return text;
  };
  if (!upnp.inner) return 'no UPnP router answered';
  let text = hop(upnp.inner);
  if (upnp.outer) text += `. Router in front: ${hop(upnp.outer)}`;
  const last = upnp.outer || upnp.inner;
  if (last.external_private) text += `. ${last.external || 'Its internet side'} is private: a router or your provider in front must forward the ports to ${last.router}`;
  return text;
}

// The address a friend adds in Moonlight: the internet side of the last router UPnP reached, when it is public.
function publicAddress(upnp) {
  if (!upnp || upnp.state !== 'ready' || !upnp.inner) return '';
  const last = upnp.outer || upnp.inner;
  return last.external && !last.external_private ? last.external : '';
}

async function copyText(text) {
  try {
    await navigator.clipboard.writeText(text);
  } catch {
    // Older browsers, or a page whose certificate the browser didn't take as secure: the selection way.
    const area = el('textarea', { readonly: '' });
    area.value = text;
    document.body.append(area);
    area.select();
    const copied = document.execCommand('copy');
    area.remove();
    if (!copied) throw new Error('copy failed');
  }
}

function addressWithCopy(address) {
  return el('span', {}, `${address} `, el('button', { type: 'button', class: 'ghost', text: 'Copy',
    title: 'Copy the address to add the console in Moonlight from outside your network',
    onclick: () => copyText(address).then(() => notice(`Copied ${address}`),
      () => notice('Copying failed: select the address and copy it by hand', true)) }));
}

function renderStatus(host, status, upnp) {
  const facts = [
    ['Stream', status.running === '1' ? `running${status.client ? ` to ${status.client}` : ''}` : 'none'],
    ['App', status.app || '–'],
    ['Pending pairings', status.pending || '0'],
    ['Version', `${host.version} (${host.commit})`],
    ['Firmware', host.firmware],
    ['Base port', String(host.port)],
    ['UPnP', upnpText(upnp)],
  ];
  const address = publicAddress(upnp);
  if (address) facts.push(['Internet address', addressWithCopy(address)]);
  // The development switch control_lan: the control socket, which has no login, answers the whole network.
  if (status.lan === '1') {
    facts.unshift(['Control socket', el('span', { class: 'warn-text',
      text: 'open to the LAN (control_lan): anyone in your network can pair devices, change this page\'s login and stop '
        + 'the host. Delete the file unless you develop on a network you trust.' })]);
  }
  $('status').replaceChildren(...facts.flatMap(([key, value]) => [el('dt', { text: key }), el('dd', {}, value)]));
}

// A device that starts waiting for a PIN is said once, wherever the visitor is on the page.
const announcedPairings = new Set();
let pairingId = '', pairingOptions = '', pairingBusy = false;
function selectPairing(id) {
  if (pairingId !== id) {
    $('pin').value = '';
    $('pin-name').value = '';
    pairingId = id;
  }
  $('pair-submit').disabled = pairingBusy || !id;
}
function resetPairing() {
  pairingOptions = '';
  $('pin-target').replaceChildren();
  $('pin-target').disabled = $('pin-target').hidden = true;
  $('pin-form').reset();
  selectPairing('');
}
$('pin-target').addEventListener('change', event => selectPairing(event.target.value));
$('setup-pair').addEventListener('click', () => {
  const target = !$('pin-target').hidden && !pairingId ? $('pin-target') : $('pin');
  target.focus();
  $('pairing-card').scrollIntoView({block: 'center'});
});
$('setup-copy').addEventListener('click', () => {
  const address = $('setup-address').textContent;
  copyText(address).then(() => notice(`Copied ${address}`),
    () => notice('Copying failed: select the address and copy it by hand', true));
});

function renderPairings(pairings) {
  const list = $('pairings'), target = $('pin-target');
  const signature = JSON.stringify(pairings);
  if (pairingOptions !== signature) {
    pairingOptions = signature;
    const active = pairings.find(p => p.id === pairingId);
    const id = active?.id || (pairings.length === 1 ? pairings[0].id : '');
    target.hidden = target.disabled = pairings.length < 2;
    target.replaceChildren(el('option', {value: '', text: 'Choose a device'}),
      ...pairings.map(p => el('option', {value: p.id, text: [p.name || 'Moonlight', p.address].filter(Boolean).join(' · ')})));
    target.value = id;
    selectPairing(id);
  }
  for (const p of pairings) {
    if (!announcedPairings.has(p.id)) {
      announcedPairings.add(p.id);
      announce(`${p.name || 'A device'} is waiting for a PIN.`);
    }
  }
  if (!pairings.length) {
    list.replaceChildren(el('li', { class: 'empty', text: 'No device is waiting for a PIN.' }));
    return;
  }
  list.replaceChildren(...pairings.map((p) => el('li', {},
    el('div', { class: 'grow' },
      el('div', { class: 'title', text: p.name || 'Moonlight' }),
      el('div', { class: 'sub', text: p.address || '' })),
    el('span', { class: 'badge', text: 'waiting for PIN' }),
    el('button', { class: 'danger', text: 'Deny', 'aria-label': `Deny: ${p.name || 'Moonlight'}`, onclick: () => denyPairing(p) }))));

}

// Streams whose numbers are open, and which had a health line at the last poll, kept while the list refreshes.
const healthOpen = new Set();
const healthSeen = new Map();

// The host decides when a stream is in trouble (src/web/stream_health.hpp, over the last readings of its polls) and sends the
// plain line and the numbers behind it. Here it is one line, with the numbers a button away: "Trouble" or "Note" starts it, so
// the border's colour is not the only sign.
function healthBox(s, key) {
  const h = s.health;
  const numbers = el('p', { class: 'numbers', id: `health-${key.replace(/[^A-Za-z0-9_-]/g, '-')}`, text: h.details });  // an id has no spaces
  numbers.hidden = !healthOpen.has(key);
  const toggle = el('button', { type: 'button', class: 'ghost', text: numbers.hidden ? 'Numbers' : 'Hide numbers',
    'aria-expanded': String(!numbers.hidden), 'aria-controls': numbers.id });
  toggle.addEventListener('click', () => {
    numbers.hidden = !numbers.hidden;
    toggle.textContent = numbers.hidden ? 'Numbers' : 'Hide numbers';
    toggle.setAttribute('aria-expanded', String(!numbers.hidden));
    if (numbers.hidden) healthOpen.delete(key); else healthOpen.add(key);
  });
  return el('div', { class: `health ${h.lossy ? 'bad' : 'warn'}` },
    el('div', { class: 'health-line' },
      el('span', {}, el('strong', { text: h.lossy ? 'Trouble:' : 'Note:' }), h.line),
      h.details ? toggle : null),
    h.details ? numbers : null);
}

function streamKey(s) {
  return s.uuid && s.uuid !== '-' ? s.uuid : `address ${s.address}`;
}

function renderStreams(streams) {
  const list = $('streams');
  // A new problem is said once, not at every poll.
  const seen = new Map();
  for (const s of streams) {
    const key = streamKey(s);
    seen.set(key, !!s.health);
    if (s.health && !healthSeen.get(key)) announce(`${s.name || s.address}: ${s.health.line}`);
  }
  healthSeen.clear();
  for (const [key, value] of seen) healthSeen.set(key, value);
  if (!streams.length) {
    list.replaceChildren(el('li', { class: 'empty', text: 'Nothing is streaming.' }));
    return;
  }
  list.replaceChildren(...streams.map((s) => {
    // "-" is the host's word for a client that is no paired device (it has no page in Devices, and can't be ended from here).
    const uuid = s.uuid && s.uuid !== '-' ? s.uuid : '';
    const who = s.name || s.address;
    const parts = [s.address, s.codec, s.hdr === '1' ? 'HDR' : null, s.mode, s.kbps !== '-' ? `${s.kbps} kbps` : null,
      sending(s), `${s.pads} pad${s.pads === '1' ? '' : 's'}`, duration(s.secs)].filter(Boolean);
    // A paired device's name leads to it in Devices, where its profiles are, without having to recall what it was named.
    const title = uuid
      ? el('button', { type: 'button', class: 'title link', text: who, title: 'Show this device in Devices',
        onclick: () => showDevice(uuid) })
      : el('div', { class: 'title', text: who });
    return el('li', {},
      el('div', { class: 'grow' },
        title,
        el('div', { class: 'sub' }, ...parts.flatMap((part, i) => (i ? [' · ', part] : [part])), latency(s.rtt_ms))),
      el('span', { class: 'badge live', text: s.role === 'joined' ? 'joined' : 'live' }),
      uuid ? el('button', { class: 'danger', text: 'End stream', 'aria-label': `End stream: ${who}`,
        onclick: () => endStream({ ...s, uuid }) }) : null,
      s.health ? healthBox(s, streamKey(s)) : null);
  }));
}

// The round trip, coloured as cloud gaming services rate it: below 40 ms good, up to 80 ms playable, above that poor.
function latency(rtt) {
  const ms = Number(rtt);
  if (!rtt || rtt === '-' || !Number.isFinite(ms)) return null;
  const rating = ms < 40 ? 'good' : ms <= 80 ? 'fair' : 'poor';
  // Above 80 ms it says so in words: the colour alone is not a sign for everyone.
  return el('span', { class: `latency ${rating}`, title: 'Round trip to the device', text: ` · ${ms} ms${rating === 'poor' ? ' (high)' : ''}` });
}

// What goes out against what the stream asked for: from 85 % good, from 60 % fair, below that poor, above 150 % no colour. No colour in the first
// seconds, while the rate is still settling, or without both values.
function sending(s) {
  if (!s.sent_kbps || s.sent_kbps === '-') return null;
  const sent = Number(s.sent_kbps), asked = Number(s.kbps);
  const text = `sending ${s.sent_kbps} kbps`;
  if (!Number.isFinite(sent) || !(asked > 0) || s.role === 'starting' || !(Number(s.secs) >= 10)) return text;
  const share = sent / asked;
  // Far above what was asked is not "good": no colour, and the stream's health line (from the host) says when it is trouble.
  // On firmware where the encoder keeps its own rate it is normal.
  const rating = share > 1.5 ? 'plain' : share >= 0.85 ? 'good' : share >= 0.6 ? 'fair' : 'poor';
  return el('span', { class: `rate ${rating}`, text: rating === 'poor' ? `${text} (low)` : text,
    title: `${Math.round(share * 100)} % of the ${asked} kbps asked for. A still picture needs less, so a low share there is no fault.` });
}

// The streams that ended lately (the host's HISTORY, newest first; src/control/stream_history.hpp). The first few show, a
// button shows the rest. Drawn again only when something changed, so that a button in it keeps the focus across the polls.
const historyShort = 5;
let historyAll = false, historyDrawn = '', lastHistory = [];
$('history-more').addEventListener('click', () => {
  historyAll = !historyAll;
  renderHistory(lastHistory);
});

// When a stream ended, in the browser's time zone: the time alone for today, else with the date. The console's clock gave
// it; one that was never set gives a year long gone.
function endedAt(unix) {
  const seconds = Number(unix);
  if (!(seconds > 1e9)) return ['End time unknown'];
  const at = new Date(seconds * 1000), now = new Date();
  const sameDay = at.toDateString() === now.toDateString();
  const text = sameDay ? `today ${at.toLocaleTimeString(document.documentElement.lang, { timeStyle: 'short' })}`
    : at.toLocaleString(document.documentElement.lang, { dateStyle: 'medium', timeStyle: 'short' });
  return ['Ended ', el('time', { datetime: at.toISOString(), text })];
}

// How the path did: a device asks for a new picture when it lost part of one, so the count says how often the picture
// broke. Today's Moonlight asks for a whole new picture and names no frames (the host offers no reference frame
// invalidation), so a count of lost frames comes only from a client that reports them; it shows when there is one.
function lossLine(h) {
  const missing = Number(h.missing_frames) || 0, asks = Number(h.recoveries) || 0, secs = Number(h.secs) || 0;
  // Include startup requests in the count. They alone do not indicate a loss.
  if (!missing && !asks) return el('div', { class: 'sub', text: 'No picture requests recorded.' });
  // A stream of 30 s is recorded with 29, so the rate counts from 20 s on.
  const perMinute = secs >= 20 && asks > 2 ? asks / (secs / 60) : 0;
  // As the running stream's health line: a loss about every 7 s or oftener is trouble, from five requests on (a short
  // stream's two at its start and one loss are no trouble).
  const rating = perMinute >= 8 && asks >= 5 ? 'poor' : perMinute >= 1 ? 'fair' : 'plain';
  const rate = perMinute >= 1 ? `, about ${perMinute >= 10 ? Math.round(perMinute) : perMinute.toFixed(1)} a minute` : '';
  const lost = missing ? `; ${missing} frame${missing === 1 ? '' : 's'} reported lost` : '';
  const text = `Asked for a new picture ${asks} time${asks === 1 ? '' : 's'}${rate}${lost}`;
  return el('div', { class: 'sub' }, el('span', { class: `rate ${rating}`, text: rating === 'poor' ? `${text} (often)` : text }));
}

// Only fixed labels, constrained selections and measurements leave the page. History names,
// addresses, timestamps and device identifiers are intentionally absent even in the preview.
function openTrial(h, host) {
  const form = $('trial-form');
  form.reset();
  const safe = (value, pattern = /^\d{1,12}$/) => pattern.test(String(value)) ? String(value) : '?';
  const lines = [
    'Current host ProsperoSunshine ' + safe(host?.version, /^\d+\.\d+\.\d+(-rc\.\d+)?(-debug)?$/) + ' / FW ' + safe(host?.firmware, /^\d+\.\d+$/),
    [safe(h.codec, /^(H\.264|HEVC|AV1)$/), safe(h.mode, /^\d+x\d+@\d+$/), 'HDR=' + safe(h.hdr)].join(' '),
    ...['secs', 'kbps', 'sent_kbps', 'rtt_ms', 'peak_rtt_ms', 'capture_losses', 'recoveries', 'missing_frames']
      .map(key => key + '=' + safe(h[key]))
  ];
  function update() {
    const choices = ['path', 'tv', 'output'].map(key => key + '=' + ($('trial-' + key).value || '?'));
    $('trial-report').textContent = [...lines, ...choices, 'client_drops=' + safe($('trial-drops').value)].join('\n');
  }
  form.oninput = update;
  update();
  $('trial').showModal();
}
$('trial-close').onclick = () => $('trial').close();
$('trial-form').onsubmit = () => {
  const link = el('a', {download: 'stream-report.txt'});
  link.href = URL.createObjectURL(new Blob([$('trial-report').textContent + '\n'], {type: 'text/plain'}));
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
};

let historyHost;
function renderHistory(history, host = historyHost) {
  historyHost = host;
  lastHistory = history;
  const drawn = JSON.stringify([document.documentElement.lang, history, host?.version, host?.firmware, historyAll, lastDevices.map((d) => d.uuid), new Date().toDateString()]);
  if (drawn === historyDrawn) return;
  historyDrawn = drawn;
  const list = $('history'), more = $('history-more');
  more.hidden = history.length <= historyShort;
  more.textContent = historyAll ? 'Show fewer' : `Show all ${history.length}`;
  more.setAttribute('aria-expanded', String(historyAll));
  if (!history.length) {
    list.replaceChildren(el('li', { class: 'empty', text: 'No stream has ended yet.' }));
    return;
  }
  list.replaceChildren(...history.slice(0, historyAll ? history.length : historyShort).map((h) => {
    // A device that is still paired leads to its page in Devices; one unpaired since keeps the name it had.
    const paired = h.uuid && h.uuid !== '-' && lastDevices.some((d) => d.uuid === h.uuid);
    const who = h.name || 'Unknown device';
    const title = paired
      ? el('button', { type: 'button', class: 'title link', text: who, title: 'Show this device in Devices',
        onclick: () => showDevice(h.uuid) })
      : el('div', { class: 'title', text: who });
    const sent = h.sent_kbps && h.sent_kbps !== '-' ? `${h.sent_kbps} kbps sent on average` : null;
    const rtt = h.rtt_ms && h.rtt_ms !== '-' ? `round trip ${h.rtt_ms} ms` : null;
    const peak = num(h.peak_rtt_ms), losses = num(h.capture_losses);
    const parts = [duration(h.secs), h.codec, h.hdr === '1' ? 'HDR' : null, h.mode !== '-' ? h.mode : null,
      Number(h.kbps) > 0 ? `${h.kbps} kbps asked` : null, sent, rtt,
      peak == null ? null : `peak ping ${peak} ms`, losses == null ? null : `capture interruptions ${losses}`,
      h.internet === '1' ? 'Small packets' : null].filter(Boolean);
    return el('li', {},
      el('div', { class: 'grow' },
        title,
        el('div', { class: 'sub' }, ...endedAt(h.ended), ...parts.flatMap((part) => [' · ', part])),
        lossLine(h),
        losses > 0 ? el('div', {class: 'sub', text: 'Capture stopped. Check for a game switch or retry with the TV on.'}) : null),
      el('button', {type: 'button', class: 'ghost', text: 'Stream report', onclick: () => openTrial(h, host)}));
  }));
}

function duration(secs) {
  const total = Number(secs) || 0;
  const h = Math.floor(total / 3600), m = Math.floor((total % 3600) / 60), s = total % 60;
  return h ? `${h} h ${m} min` : m ? `${m} min ${s} s` : `${s} s`;
}

// As duration(), without the seconds once it is a minute or more: for text that shouldn't change at every poll.
function durationCoarse(secs) {
  const total = Number(secs) || 0;
  const h = Math.floor(total / 3600), m = Math.floor((total % 3600) / 60);
  return h ? `${h} h ${m} min` : m ? `${m} min` : `${total} s`;
}

// Players: who plays as each console profile right now, which streams play or only watch, and how their connection does.
// The host sends seats (its controllers on the console and the console's profiles, src/control/seat_list.hpp) and each
// stream's link (ping and lost-picture series, src/control/link_trace.hpp) with the overview; an older host sends neither,
// and the view says so. The host can't see a controller at the console itself, only which profiles are signed in and
// which of them one of its stream controllers plays as: the view never claims more.
//
// The view is built anew at every poll and patched into the page (morph), so nothing flickers and a focused button keeps
// the focus. Its buttons carry what they act on in data-act and data-uuid, and one listener looks the stream up at the
// click: a node that stays across polls keeps the listener it was made with, so no listener may hold old data.

let lastOverview = null;
const missingPictures = new Set();  // profiles whose picture answered with an error: they show their initial from then on
const playersFlash = { key: null, until: 0 };
let seenAlerts = new Set();
const idleWarn = 600;  // a stream controller without input for 10 minutes is probably forgotten

// Attributes the page changes by itself, kept when the new tree doesn't have them: a picture's src (set after insertion,
// so that a tree built only to be compared loads nothing) and a <details> opened by the visitor.
const keptAttributes = new Set(['src', 'open']);

function morph(live, wanted) {
  if (live.nodeType !== wanted.nodeType || live.nodeName !== wanted.nodeName) { live.replaceWith(wanted); return; }
  if (live.nodeType === Node.TEXT_NODE) { if (live.data !== wanted.data) live.data = wanted.data; return; }
  if (live.nodeType !== Node.ELEMENT_NODE) return;
  for (const a of [...live.attributes]) {
    if (!wanted.hasAttribute(a.name) && !keptAttributes.has(a.name)) live.removeAttribute(a.name);
  }
  for (const a of [...wanted.attributes]) if (live.getAttribute(a.name) !== a.value) live.setAttribute(a.name, a.value);
  morphChildren(live, wanted);
}

// Children with a data-key are matched by it wherever they are, the others by position and tag.
function morphChildren(live, wanted) {
  const keyed = new Map();
  for (const n of live.childNodes) if (n.nodeType === Node.ELEMENT_NODE && n.dataset.key) keyed.set(n.dataset.key, n);
  const target = [...wanted.childNodes];
  target.forEach((n, i) => {
    const key = n.nodeType === Node.ELEMENT_NODE ? n.dataset.key : '';
    let current = live.childNodes[i] || null;
    if (key) {
      const found = keyed.get(key);
      if (!found) { live.insertBefore(n, current); return; }
      keyed.delete(key);
      if (found !== current) live.insertBefore(found, current);
      current = found;
    } else if (!current || current.nodeName !== n.nodeName || (current.nodeType === Node.ELEMENT_NODE && current.dataset.key)) {
      live.insertBefore(n, current);
      return;
    }
    morph(current, n);
  });
  while (live.childNodes.length > target.length) live.lastChild.remove();
}

// Small line icons, drawn in the text's colour.
const svgNS = 'http://www.w3.org/2000/svg';
function svgEl(tag, attrs = {}, ...children) {
  const node = document.createElementNS(svgNS, tag);
  for (const [key, value] of Object.entries(attrs)) node.setAttribute(key, value);
  for (const child of children) if (child != null) node.append(child);
  return node;
}

const iconPaths = {
  // A controller with waves over it: a stream's controller, which plays from somewhere else.
  stream: ['M6.5 10h11a4.5 4.5 0 0 1 4.5 4.5v1a3 3 0 0 1-5.4 1.8L15.5 16h-7l-1.1 1.3A3 3 0 0 1 2 15.5v-1A4.5 4.5 0 0 1 6.5 10z',
    'M6.5 12.2v3', 'M5 13.7h3', 'M16 12.8h.01', 'M18 14.6h.01', 'M9.5 6.6a3.5 3.5 0 0 1 5 0', 'M7.2 4.2a6.8 6.8 0 0 1 9.6 0'],
  // A DualSense: the console's own controllers, which the host doesn't see.
  console: ['M7 6h10c2.2 0 3.6 1.6 4.2 4l1.2 5.6c.5 2.4-1.9 4-3.6 2.4L16.5 15.6h-9l-2.3 2.4c-1.7 1.6-4.1 0-3.6-2.4L2.8 10C3.4 7.6 4.8 6 7 6z',
    'M9.5 6v3.5h5V6', 'M8.2 12.6h.01', 'M15.8 12.6h.01'],
  internet: ['M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0-18z', 'M3 12h18',
    'M12 3c2.4 2.5 3.6 5.5 3.6 9s-1.2 6.5-3.6 9c-2.4-2.5-3.6-5.5-3.6-9S9.6 5.5 12 3z'],
  home: ['M3 11.5L12 4l9 7.5', 'M5.5 9.8V20h13V9.8', 'M10 20v-5h4v5'],
  eye: ['M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z', 'M12 9.5a2.5 2.5 0 1 0 0 5a2.5 2.5 0 1 0 0-5z'],
  warn: ['M12 3.5L22 20.5H2z', 'M12 10v4.5', 'M12 17.5h.01'],
};

function icon(name) {
  return svgEl('svg', { class: `icon icon-${name}`, viewBox: '0 0 24 24', 'aria-hidden': 'true', focusable: 'false' },
    ...iconPaths[name].map((d) => svgEl('path', { d })));
}

// A number from the host's text, or null for "-", "" and anything else that isn't one.
function num(value) {
  if (value == null || value === '-' || value === '') return null;
  const n = Number(value);
  return Number.isFinite(n) ? n : null;
}

function initial(name) {
  const first = [...(name || '?').trim()][0] || '?';
  return first.toUpperCase();
}

// A profile's picture, or its initial in a circle when it has none. The picture is asked for once it is in the page.
function avatar(id, big = false) {
  const name = userName(id);
  const cls = `avatar${big ? ' big' : ''}`;
  if (missingPictures.has(id)) return el('span', { class: `${cls} blank`, 'aria-hidden': 'true', text: initial(name) });
  return el('img', { class: cls, alt: '', 'data-pic': id, 'data-initial': initial(name), width: big ? '40' : '22', height: big ? '40' : '22' });
}

// Also for a picture the morph kept from another profile (src is kept across polls, data-pic is not). Each picture gets its
// error listener once, which looks at the profile the picture shows when the error comes.
const pictureSrc = (id) => `/api/users/${encodeURIComponent(id)}/picture`;
const watchedPictures = new WeakSet();
function pictureFailed(event) {
  const img = event.currentTarget;
  const id = img.dataset.pic;
  if (!id || img.getAttribute('src') !== pictureSrc(id)) return;  // an error of a picture it no longer shows
  missingPictures.add(id);
  img.replaceWith(el('span', { class: `${img.className} blank`, 'aria-hidden': 'true', text: img.dataset.initial || '?' }));
}

function loadPictures(root) {
  for (const img of root.querySelectorAll('img[data-pic]')) {
    const src = pictureSrc(img.dataset.pic);
    if (img.getAttribute('src') === src) continue;
    if (!watchedPictures.has(img)) {
      watchedPictures.add(img);
      img.addEventListener('error', pictureFailed);
    }
    img.src = src;
  }
}

const padsOf = (data) => (data.seats && data.seats.pads) || [];
const deviceOf = (data, uuid) => (data.devices || []).find((d) => d.uuid === uuid) || null;
const streamOf = (data, uuid) => (uuid && uuid !== '-' ? (data.streams || []).find((s) => s.uuid === uuid) : null) || null;

const unknownDevice = 'A device the host doesn\'t know';

function nameOf(data, uuid) {
  if (!uuid || uuid === '-') return unknownDevice;
  const device = deviceOf(data, uuid);
  if (device && device.name) return device.name;
  const s = streamOf(data, uuid);
  return s ? (s.name || s.address) : 'A device';
}

// "Phone's controller", or the words for a controller whose device the host doesn't know.
function controllerOf(data, p) {
  return p.uuid && p.uuid !== '-' ? `${nameOf(data, p.uuid)}'s controller` : 'A controller of a device the host doesn\'t know';
}

// A controller on the console that plays as no profile: why, as far as the host knows. The console only asks who uses it
// when the host seated it nowhere, the console gives it to nobody and nothing is wrong.
function padLimbo(p) {
  if (p.problem === 'unseated') return 'unseated';
  if (p.seat === '-' && p.problem === '-' && p.bus === 'none') return 'asks';
  return 'unknown';
}

function unseatedText(p) {
  return `${p.seat !== '-' ? userName(p.seat) : 'its profile'} was taken from it or signed out on the console`;
}

// Left behind on the console: what the host says (problem kept, or not streaming), seen in two polls in a row, since streams
// and seats are read a few milliseconds apart and one poll during a reconnect can disagree. Worked out once per poll.
const padKey = (p) => `${p.nr}:${p.uuid}`;
let keptTrack = { data: null, seen: new Set(), confirmed: new Set() };
function keptPads(data) {
  if (keptTrack.data !== data) {
    const seen = new Set(padsOf(data).filter((p) => p.state === 'on' && (p.problem === 'kept' || p.streaming === '0')).map(padKey));
    keptTrack = { data, seen, confirmed: new Set([...seen].filter((k) => keptTrack.seen.has(k))) };
  }
  return keptTrack.confirmed;
}
const isKept = (data, p) => keptPads(data).has(padKey(p));

// The turn while a guest drives the holder's controller (SEATS' pass line), else null.
const passTurn = (data) => {
  const pass = data.seats && data.seats.pass;
  return pass && pass.state === 'guest' ? pass : null;
};
// The holder's controller passed to the guest: the holder's pad in the profile the pass line names. It plays for the guest.
const isPassed = (data, p) => {
  const turn = passTurn(data);
  return !!turn && p.state === 'on' && p.uuid === turn.holder && !!turn.as && turn.as !== '-' && p.as === turn.as;
};

// What a stream does: plays (as which profiles), holds profiles while its input waits, or watches and why. null from a host
// that doesn't send seats.
function streamPlay(data, s) {
  if (!data.seats) return null;
  const uuid = s.uuid && s.uuid !== '-' ? s.uuid : '';
  const pads = uuid ? padsOf(data).filter((p) => p.uuid === uuid) : [];
  // The holder's controller passed to a guest isn't the holder's to play while the turn runs.
  const holding = pads.filter((p) => p.state === 'on' && p.as !== '-' && !isPassed(data, p));
  const as = [...new Set(holding.map((p) => p.as))];
  if (holding.some((p) => p.waits !== '1')) return { plays: true, as, pads };
  if (holding.length) {
    return { plays: false, waits: true, as, pads,
      why: `Input waits: no game in front, and ${as.map(userName).join(', ')} can't use the console's menus.` };
  }
  const pass = data.seats.pass;
  if (uuid && pads.some((p) => isPassed(data, p))) {
    return { plays: false, passed: true, pads,
      why: `its controller is passed to ${nameOf(data, pass.guest)}, who plays as ${userName(pass.as)}. Tap Up+Square to take it back.` };
  }
  // A guest driving another player's controller (passCard) plays as the profile that controller plays as.
  if (uuid && pass && pass.state === 'guest' && pass.guest === uuid) {
    const passedAs = pass.as && pass.as !== '-' ? [pass.as] : [];
    // With no game in front (the home screen, a media app, the store) its input waits: the host holds it back until a game
    // is there again, and says so on the pass line.
    if (pass.waits === '1') {
      return { plays: false, waits: true, as: passedAs, pads,
        why: `Input waits until a game is in front. It plays ${nameOf(data, pass.holder)}'s controller.` };
    }
    return { plays: true, as: passedAs, pads, passedBy: nameOf(data, pass.holder) };
  }
  const device = uuid ? deviceOf(data, uuid) : null;
  const limbo = pads.filter((p) => p.state === 'on').map(padLimbo);
  let why;
  if (device && device.profiles === 'none') why = 'its device is set to watch only (Devices, Profiles).';
  else if (pads.some((p) => p.state === 'released')) why = 'its controller was released from this page. It comes back at its next button press.';
  else if (limbo.includes('unseated')) why = `its controller is on the console, but ${unseatedText(pads.find((p) => p.problem === 'unseated'))}, and its input reaches no one.`;
  else if (limbo.includes('asks')) why = 'the console asks who uses its controller. The player answers on the stream.';
  else if (limbo.length) why = 'its controller is on the console, but the host doesn\'t know which profile it plays as.';
  else if (pads.some((p) => p.state === 'watching')) why = 'no profile is free for its controller: none is set, all are taken, someone signed it in at the console, or a controller at the console plays as it. A button press tries again. With Take over on (Settings, Controller), holding Up+Triangle 2 s takes a profile from a controller at the console.';
  else if (pads.some((p) => p.state === 'announced')) why = 'its controller hasn\'t been used yet. It joins at its first button press.';
  else why = 'it has no controller.';
  return { plays: false, why, pads };
}

// The problems worth acting on, in plain words, each with the device to act on.
function alertsOf(data) {
  const alerts = [];
  for (const p of padsOf(data)) {
    if (p.state !== 'on') continue;
    const uuid = p.uuid && p.uuid !== '-' ? p.uuid : '';
    const whose = controllerOf(data, p);
    const profile = p.as !== '-' ? userName(p.as) : '';
    const blocks = profile ? ` While it is on the console, a game may ignore a controller at the console that plays as ${profile}.` : '';
    const idle = num(p.idle);
    if (p.problem === 'kept' || p.streaming === '0') {
      if (!isKept(data, p)) continue;
      alerts.push({ key: `kept:${padKey(p)}`, uuid, streaming: false,
        text: `${whose} is still on the console${profile ? ` as ${profile}` : ''}, although ${uuid ? nameOf(data, uuid) : 'its device'} no longer streams.${blocks}` });
    } else if (profile && idle != null && idle >= idleWarn) {
      alerts.push({ key: `idle:${padKey(p)}`, uuid, streaming: true,
        text: `${whose} plays as ${profile} and has had no input for ${durationCoarse(idle)}.${blocks}` });
    } else if (p.problem === 'unseated') {
      alerts.push({ key: `unseated:${padKey(p)}`, uuid, streaming: true,
        text: `${whose} reaches no one: ${unseatedText(p)}. `
          + 'Release the controller, and its next button press joins again.' });
    }
  }
  return alerts;
}

// The ping as a badge, coloured as Overview colours the round trip: below 40 ms good, up to 80 ms fair, above poor, which
// also says "high" in words.
function pingBadge(rtt) {
  const ms = num(rtt);
  if (ms == null) return el('span', { class: 'badge ping nums', title: 'Round trip of the stream\'s control connection', text: 'ping unknown' });
  const rating = ms < 40 ? 'good' : ms <= 80 ? 'fair' : 'poor';
  return el('span', { class: `badge ping nums ${rating}`, title: 'Round trip of the stream\'s control connection',
    text: `ping ${ms} ms${rating === 'poor' ? ' · high' : ''}` });
}

function netBadge(s) {
  if (!s || !s.link) return null;
  return el('span', { class: 'badge net', title: 'Moonlight chooses the packet size. The network path is unknown.',
    text: s.link.internet ? 'Small packets' : 'Standard packets' });
}

function modeText(mode) {
  const m = /^(\d+)x(\d+)@(\d+)$/.exec(mode || '');
  return m ? `${m[1]}×${m[2]} at ${m[3]} fps` : (mode && mode !== '-' ? mode : null);
}

function niceTop(value) {
  for (const step of [10, 20, 30, 50, 80, 100, 150, 200, 300, 400, 500, 750, 1000, 1500, 2000]) if (value <= step) return step;
  return Math.ceil(value / 1000) * 1000;
}

// The last minutes of a stream's ping: one slot per step, the newest at the right, a gap where it is unknown, and a red
// tick along the bottom for each step in which the device asked for a new picture. The scale starts at 0 and ends at a
// round value a little above the highest reading (10 ms at least), so a flat few milliseconds sit mid-height and spikes
// stay inside. The numbers are written next to it; the graph has them as its text alternative too.
function linkGraph(s) {
  const link = s.link;
  // Both series end with the newest step; should their lengths ever differ, only the steps both have are drawn.
  const allRtt = Array.isArray(link.rtt) ? link.rtt : [], allLost = Array.isArray(link.lost) ? link.lost : [];
  const n = Math.min(allRtt.length, allLost.length);
  const rtt = allRtt.slice(allRtt.length - n), lost = allLost.slice(allLost.length - n);
  const step = Number(link.step) > 0 ? Number(link.step) : 2;
  if (!n) return el('div', { class: 'sub', text: 'No ping readings yet: the stream has just started.' });
  const known = rtt.filter((v) => typeof v === 'number' && Number.isFinite(v));
  const lostSteps = lost.filter((v) => Number(v) > 0).length;
  const lostTotal = lost.reduce((sum, v) => sum + (Number(v) > 0 ? Number(v) : 0), 0);
  const span = durationCoarse(n * step);
  const slots = Math.max(150, n), W = 300, H = 48, top = niceTop(Math.max(10, Math.max(0, ...known) * 1.1));
  const lineTop = 4, lineBottom = H - 9;
  const x = (i) => ((slots - n + i + 0.5) * W) / slots;
  const y = (v) => lineBottom - ((lineBottom - lineTop) * Math.min(v, top)) / top;
  let d = '', run = 0;
  rtt.forEach((v, i) => {
    if (typeof v !== 'number' || !Number.isFinite(v)) {
      if (run === 1) d += 'h0.1';  // a lone reading between gaps still shows, as a dot
      run = 0;
      return;
    }
    d += `${run ? 'L' : 'M'}${x(i).toFixed(1)} ${y(v).toFixed(1)}`;
    run += 1;
  });
  if (run === 1) d += 'h0.1';
  const stats = known.length
    ? `min ${Math.min(...known)} · avg ${Math.round(known.reduce((a, b) => a + b, 0) / known.length)} · max ${Math.max(...known)} ms`
    : 'no ping reading';
  const lostText = lostTotal ? `asked for a new picture ${lostTotal} time${lostTotal === 1 ? '' : 's'}` : 'no new picture asked for';
  const label = `Ping over the last ${span}: ${stats}; ${lostText}${lostTotal ? ` (in ${lostSteps} of ${n} readings)` : ''}.`;
  const tickWidth = Math.max(1.5, W / slots);
  const graph = svgEl('svg', { class: 'spark', viewBox: `0 0 ${W} ${H}`, preserveAspectRatio: 'none', role: 'img', 'aria-label': label },
    svgEl('title', {}, label),
    svgEl('line', { class: 'base', x1: '0', x2: String(W), y1: String(lineBottom), y2: String(lineBottom) }),
    d ? svgEl('path', { class: 'line', d }) : null,
    ...lost.map((v, i) => (Number(v) > 0
      ? svgEl('rect', { class: 'lost', x: (x(i) - tickWidth / 2).toFixed(1), y: String(H - 6), width: tickWidth.toFixed(1), height: '6' })
      : null)));
  return el('div', { class: 'link-row' },
    pingBadge(s.rtt_ms),
    el('div', { class: 'spark-box' }, el('span', { class: 'spark-top nums', 'aria-hidden': 'true', text: `${top} ms` }), graph),
    el('div', { class: 'spark-stats nums' },
      el('div', { text: stats }),
      el('div', {}, el('span', { class: lostTotal ? 'warn-text' : '', text: lostText,
        title: 'Counts the device\'s requests for a new picture and its reports of lost frames' }), ` · last ${span}`)));
}

function profileBadges(prof) {
  const badges = [];
  if (prof.front === '1') badges.push(el('span', { class: 'badge front', title: 'The profile whose home screen or game the TV shows', text: 'In front' }));
  const countdown = num(prof.sign_out_in);
  if (prof.host === 'signed') {
    const when = countdown == null ? '' : countdown > 0 ? ` · signs out in ${countdown} s` : ' · signs out soon';
    badges.push(el('span', { class: 'badge host-signed nums', text: `Signed in by the host${when}`,
      title: 'The host signed it in for a stream, and signs it out 45 s after its last stream controller left' }));
  } else if (prof.host === 'kept') {
    badges.push(el('span', { class: 'badge signed', text: 'Kept signed in',
      title: 'The host signed it in for a stream and left it signed in because it was in front' }));
  } else if (prof.signed_in === '1') {
    badges.push(el('span', { class: 'badge signed', text: 'Signed in' }));
  } else if (prof.signed_in === '0') {
    badges.push(el('span', { class: 'badge off', text: 'Not signed in' }));
  } else {
    badges.push(el('span', { class: 'badge off', text: 'Sign-in unknown' }));
  }
  return badges;
}

// A stream controller playing as a profile, under that profile.
function holderLine(data, p) {
  const uuid = p.uuid && p.uuid !== '-' ? p.uuid : '';
  const s = streamOf(data, uuid);
  const name = nameOf(data, p.uuid);
  const idle = num(p.idle);
  const long = idle != null && idle >= idleWarn;
  const stale = isKept(data, p);
  const notes = [];
  if (stale) notes.push(el('span', { class: 'warn-text', text: 'its device no longer streams' }));
  if (p.problem === 'moved' && p.seat !== '-') notes.push(el('span', { class: 'warn-text', text: `the console moved it here from ${userName(p.seat)}` }));
  if (p.waits === '1') notes.push(el('span', { class: 'warn-text', text: 'input waits: no game in front, and this profile can\'t use the console menus' }));
  if (isPassed(data, p)) notes.push(el('span', { class: 'muted', text: `passed to ${nameOf(data, passTurn(data).guest)}, who plays on it` }));
  return el('div', { class: `holder${stale || long ? ' bad' : ''}` },
    icon('stream'),
    s ? el('button', { type: 'button', class: 'link', 'data-act': 'stream', 'data-uuid': uuid, text: name,
      title: 'Show its stream', 'aria-label': `${name}: show its stream` }) : el('strong', { text: name }),
    netBadge(s),
    s ? pingBadge(s.rtt_ms) : null,
    el('span', { class: `nums ${long ? 'warn-text' : 'muted'}`, text: idle == null ? 'no input yet' : `idle ${duration(idle)}${long ? ' (long)' : ''}` }),
    p.role === 'host' ? el('span', { class: 'badge', text: 'host controller', title: 'The first device to bring a controller: it has PS and Create unless the console menus are set per profile' }) : null,
    p.menu_buttons === '1' && !stale ? el('span', { class: 'badge', text: 'PS menu', title: 'This stream controller can use PS and Create' }) : null,
    ...notes);
}

// A profile's card lists the controllers that are on the console in it. One that isn't (released, announced, watching)
// has no profile in SEATS, as the host keeps no seat for a slot off the console: its stream's card says what it waits for.
function profileCard(data, prof) {
  const pads = padsOf(data);
  const holders = pads.filter((p) => p.state === 'on' && p.as === prof.id);
  const lines = holders.map((p) => holderLine(data, p));
  // Controllers at the console on it that aren't the host's (the console's controller table; unknown: '-').
  const atConsole = num(prof.controllers);
  if (atConsole) {
    lines.push(el('div', { class: 'holder quiet' }, icon('console'),
      el('strong', { text: atConsole === 1 ? 'Controller at the console' : `${atConsole} controllers at the console` }),
      el('span', { text: 'a stream on this profile only watches' })));
  } else if (!holders.length) {
    if (prof.host === 'signed' || prof.host === 'kept') {
      lines.push(el('div', { class: 'holder quiet' }, icon('console'), el('strong', { text: 'No stream controller' }),
        el('span', { text: 'a controller at the console can play as it' })));
    } else if (prof.signed_in === '1') {
      lines.push(el('div', { class: 'holder quiet' }, icon('console'), el('strong', { text: 'At the console' }),
        el('span', { text: atConsole === 0 ? 'signed in there, no controller on it: a stream can play as it'
          : 'signed in there; a controller at the console can play as it' })));
    }
  }
  const flash = playersFlash.key === `profile:${prof.id}` && Date.now() < playersFlash.until;
  return el('li', { class: `pcard${flash ? ' flash' : ''}`, 'data-key': `profile:${prof.id}` },
    el('div', { class: 'pc-head' },
      avatar(prof.id, true),
      el('div', { class: 'pc-name' },
        el('div', { class: 'title', text: userName(prof.id) }),
        el('div', { class: 'badges' }, ...profileBadges(prof)))),
    lines.length ? el('div', { class: 'holders' }, ...lines) : null);
}

function profilesCard(data) {
  const pads = padsOf(data);
  const all = data.seats.profiles || [];
  const held = (prof) => pads.some((p) => p.state === 'on' && p.as === prof.id);
  const rank = (prof) => (held(prof) ? 0 : prof.signed_in !== '0' || prof.host !== '-' ? 1 : 2);
  const sorted = all.map((prof, i) => ({ prof, i }))
    .sort((a, b) => rank(a.prof) - rank(b.prof) || (b.prof.front === '1') - (a.prof.front === '1') || a.i - b.i)
    .map((x) => x.prof);
  const cards = sorted.filter((prof) => rank(prof) < 2);
  const rest = sorted.filter((prof) => rank(prof) === 2);
  return el('div', { class: 'card', 'data-key': 'profiles' },
    el('h2', { text: 'Profiles' }),
    el('p', { class: 'muted intro', text: 'Who plays as each console profile now. While a stream\'s controller plays as a profile, '
      + 'a game may ignore a controller at the console that plays as the same profile.' }),
    !all.length ? el('p', { class: 'muted', text: 'The console reported no profiles.' }) : null,
    cards.length ? el('ul', { class: 'list' }, ...cards.map((prof) => profileCard(data, prof))) : null,
    rest.length ? el('div', { class: 'rest' },
      el('span', { class: 'muted', text: `Not signed in (${rest.length}):` }),
      el('ul', { class: 'chips' }, ...rest.map((prof) => el('li', { class: 'chip', 'data-key': `rest:${prof.id}` },
        avatar(prof.id), el('span', { text: userName(prof.id) }))))) : null);
}

// Lines about a stream's controllers that its play line doesn't say.
function controllerNotes(data, play) {
  if (!play) return [];
  const notes = [];
  for (const p of play.pads) {
    const limbo = p.state === 'on' && p.as === '-' ? padLimbo(p) : null;
    if (limbo === 'asks' && play.plays) notes.push('The console asks who uses one of its controllers. The player answers on the stream.');
    if (limbo === 'unknown' && (play.plays || play.waits)) notes.push('The host doesn\'t know which profile one of its controllers plays as.');
    if (p.problem === 'unseated' && (play.plays || play.waits)) notes.push(`A controller reaches no one: ${unseatedText(p)}.`);
    if (p.problem === 'moved' && p.seat !== '-' && p.as !== '-') notes.push(`The console moved a controller from ${userName(p.seat)} to ${userName(p.as)}.`);
    if (p.waits === '1' && !play.waits) notes.push(`Input waits: no game in front, and ${p.as !== '-' ? userName(p.as) : 'its profile'} can't use the console's menus.`);
    if (p.state === 'announced' && play.plays) notes.push('One more controller hasn\'t been used yet. It joins at its first button press.');
  }
  return [...new Set(notes)];
}

function streamCard(data, s) {
  const uuid = s.uuid && s.uuid !== '-' ? s.uuid : '';
  const who = s.name || s.address;
  const play = streamPlay(data, s);
  const key = `stream:${streamKey(s)}`;
  const flash = playersFlash.key === key && Date.now() < playersFlash.until;
  const facts = [s.address, modeText(s.mode), s.codec, s.hdr === '1' ? 'HDR' : null, duration(s.secs)].filter(Boolean);
  const hasOn = play && play.pads.some((p) => p.state === 'on');
  let playLine = null;
  if (play && play.plays) {
    playLine = el('div', { class: 'play' }, el('strong', { text: 'Plays as' }),
      ...play.as.map((id) => el('span', { class: 'who' }, avatar(id), el('span', { text: userName(id) }))),
      play.passedBy ? el('span', { class: 'muted', text: `passed by ${play.passedBy}` }) : null);
  } else if (play && play.waits) {
    playLine = el('div', { class: 'play' }, el('strong', { text: 'Holds' }),
      ...play.as.map((id) => el('span', { class: 'who' }, avatar(id), el('span', { text: userName(id) }))),
      el('span', { class: 'warn-text', text: play.why }));
  } else if (play) {
    playLine = el('div', { class: 'play watch' }, icon('eye'), el('span', {}, el('strong', { text: play.passed ? 'Passed: ' : 'Watches: ' }), play.why));
  }
  return el('li', { class: `pcard${flash ? ' flash' : ''}`, 'data-key': key },
    el('div', { class: 'pc-head' },
      uuid ? el('button', { type: 'button', class: 'title link', 'data-act': 'device', 'data-uuid': uuid, text: who,
        title: 'Show this device in Devices' }) : el('span', { class: 'title', text: who }),
      netBadge(s),
      play ? el('span', { class: `badge ${play.plays ? 'plays' : play.waits ? 'waits' : 'watches'}`,
        text: play.plays ? 'Plays' : play.waits ? 'Input waits' : play.passed ? 'Passed' : 'Watches' }) : null),
    el('div', { class: 'sub nums' }, // the address may be long (IPv6) and may break; the rest keeps each fact on one line
      ...facts.flatMap((fact, i) => [i ? ' · ' : null, el('span', { class: i ? 'fact' : '', text: fact })])),
    playLine,
    ...controllerNotes(data, play).map((text) => el('p', { class: 'oddity', text })),
    el('div', { class: 'pc-foot' },
      s.link ? linkGraph(s) : el('div', { class: 'link-row' }, pingBadge(s.rtt_ms)),
      uuid ? el('div', { class: 'pc-actions' },
        hasOn ? el('button', { type: 'button', 'data-act': 'release', 'data-uuid': uuid, text: 'Release controller',
          'aria-label': `Release controller: ${who}`, title: 'Take its controllers off the console; the stream goes on' }) : null,
        el('button', { type: 'button', class: 'danger', 'data-act': 'end', 'data-uuid': uuid, text: 'End stream',
          'aria-label': `End stream: ${who}` })) : null));
}

function watchingCard(data, watchers) {
  return el('div', { class: 'card', 'data-key': 'watching' },
    el('h2', {}, 'Watching ', el('span', { class: 'badge nums', text: String(watchers.length) })),
    watchers.length
      ? el('ul', { class: 'list watch' }, ...watchers.map((s) => {
        const since = new Date(Date.now() - (Number(s.secs) || 0) * 1000);
        const where = s.link ? (s.link.internet ? 'Small packets' : 'Standard packets') : null;
        return el('li', { 'data-key': `watch:${streamKey(s)}` },
          icon('eye'),
          el('span', { class: 'title', text: s.name || s.address }),
          el('span', { class: 'nums', text: modeText(s.mode) || 'size unknown' }),
          el('span', { class: 'sub nums', text: [where, `since ${since.toLocaleTimeString(document.documentElement.lang, { timeStyle: 'short' })} (${durationCoarse(s.secs)})`].filter(Boolean).join(' · ') }));
      }))
      : el('p', { class: 'muted', text: 'Nobody is only watching.' }));
}

// Passing the controller (src/input/pass_control.hpp): a device that only watches asked for the controller of the player in
// front, or drives it now. The holder answers here or on its controller; each button carries the guest's uuid, so one drawn
// for a request that has ended since answers nothing.
function passCard(data) {
  const pass = data.seats && data.seats.pass;
  if (!pass || (pass.state !== 'pending' && pass.state !== 'guest')) return null;
  const uuid = pass.guest && pass.guest !== '-' ? pass.guest : '';
  const guest = nameOf(data, pass.guest), holder = nameOf(data, pass.holder);
  const button = (act, cls, text, label) => (uuid
    ? el('button', { type: 'button', class: cls, 'data-act': act, 'data-uuid': uuid, text, 'aria-label': `${label}: ${guest}` }) : null);
  if (pass.state === 'pending') {
    const left = num(pass.left);
    return el('div', { class: 'card pass', 'data-key': 'pass' },
      el('h2', { text: 'Controller request' }),
      el('p', {}, el('strong', { text: guest }), ` asks for ${holder}'s controller.`,
        left != null ? el('span', { class: 'muted nums', text: ` ${left} s left to answer.` }) : null),
      el('p', { class: 'muted', text: `On the controller: hold Up+Square for 3 s to accept, tap Down+Square to decline.` }),
      el('div', { class: 'alert-actions' },
        button('pass-accept', 'primary', 'Accept', 'Pass the controller to'),
        button('pass-decline', '', 'Decline', 'Decline the request of')));
  }
  return el('div', { class: 'card pass', 'data-key': 'pass' },
    el('h2', { text: 'Controller passed' }),
    el('p', {}, el('strong', { text: guest }), ` plays for ${holder}.`),
    el('p', { class: 'muted', text: 'On the controller: tap Up+Square to take it back.' }),
    el('div', { class: 'alert-actions' }, button('pass-take_back', 'primary', 'Take back', 'Take the controller back from')));
}

async function passAnswer(action, uuid) {
  const who = nameOf(lastOverview || {}, uuid);
  try {
    await api('/api/pass', { action, uuid });
    await refreshAfterChange();
    notice(action === 'accept' ? `${who} has the controller now.`
      : action === 'decline' ? `${who}'s request was declined.` : `The controller is back from ${who}.`);
    keepPlayersFocus(uuid);
  } catch (e) { failed(e); }
}

function alertsBlock(data, alerts) {
  return el('div', { class: 'alerts', 'data-key': 'alerts', role: 'group', 'aria-label': 'Problems' },
    ...alerts.map((a) => el('div', { class: 'alert', 'data-key': a.key },
      icon('warn'),
      el('p', {}, el('strong', { text: 'Problem: ' }), a.text),
      a.uuid ? el('div', { class: 'alert-actions' },
        el('button', { type: 'button', class: 'primary', 'data-act': 'release', 'data-uuid': a.uuid, text: 'Release controller',
          'aria-label': `Release controller: ${nameOf(data, a.uuid)}` }),
        a.streaming ? el('button', { type: 'button', class: 'danger', 'data-act': 'end', 'data-uuid': a.uuid, text: 'End stream',
          'aria-label': `End stream: ${nameOf(data, a.uuid)}` }) : null) : null)));
}

function playersCounts(data) {
  const streams = data.streams || [];
  const plays = streams.map((s) => streamPlay(data, s));
  return { streams: streams.length, playing: plays.filter((p) => p && p.plays).length,
    waiting: plays.filter((p) => p && p.waits).length,
    watchers: streams.filter((s, i) => plays[i] && !plays[i].plays && !plays[i].waits) };
}

// "2 playing · 1 input held back · 1 watching": a stream that holds a profile while its input waits is neither playing nor
// watching.
function countsText(c) {
  return [`${c.playing} playing`, c.waiting ? `${c.waiting} input held back` : null, `${c.watchers.length} watching`].filter(Boolean).join(' · ');
}

// Overview's one line about Players, drawn again only when it changes so that its button keeps the focus.
let playersLineDrawn = '';
function renderPlayersLine(data, alerts) {
  const box = $('players-line');
  const c = playersCounts(data);
  if (!data.seats || (!c.streams && !alerts.length)) {
    box.hidden = true;
    playersLineDrawn = '';
    return;
  }
  const asking = data.seats.pass && data.seats.pass.state === 'pending';
  const text = [c.streams ? countsText(c) : null, asking ? 'a controller request waits' : null,
    alerts.length ? `${alerts.length} problem${alerts.length === 1 ? '' : 's'} with controllers` : null].filter(Boolean).join(' · ');
  box.hidden = false;
  if (text === playersLineDrawn) return;
  playersLineDrawn = text;
  box.replaceChildren(el('span', { class: alerts.length ? 'warn-text' : '' }, alerts.length ? icon('warn') : null, alerts.length ? ' ' : null, text),
    el('button', { type: 'button', class: 'inline-link', text: 'See Players', onclick: () => {
      selectTab('players');
      $('tabbutton-players').focus();
    } }));
}

function renderPlayers(data) {
  lastOverview = data;
  const alerts = data.seats ? alertsOf(data) : [];
  // A new problem is said once, and only once the profiles have their names.
  if (!data.seats || consoleUsers) {
    const fresh = alerts.filter((a) => !seenAlerts.has(a.key));
    if (fresh.length) announce(fresh.map((a) => a.text).join(' '));
    seenAlerts = new Set(alerts.map((a) => a.key));
  }
  renderPlayersLine(data, alerts);
  if (currentTab !== 'players') return;
  const streams = data.streams || [];
  const c = playersCounts(data);
  const front = data.seats ? (data.seats.profiles || []).find((p) => p.front === '1') : null;
  const screen = data.foreground;
  const onScreen = screen?.state === 'title' ? screen.name
    : screen?.state === 'system' ? 'PS5 home or system menu' : 'Foreground unavailable';
  const summary = !streams.length ? 'Nobody is streaming'
    : `${streams.length} stream${streams.length === 1 ? '' : 's'}${data.seats ? ` · ${countsText(c)}` : ''}`;
  const cards = [
    el('div', { class: 'card', 'data-key': 'summary' },
      el('h2', { text: 'Players', tabindex: '-1' }),  // where the focus goes when the button pressed is gone (keepPlayersFocus)
      el('p', { class: 'players-summary nums' }, summary,
        front ? el('span', { class: 'muted', text: ` · ${userName(front.id)} in front on the console` }) : null),
      screen ? el('p', { class: 'players-screen', 'data-key': 'console-screen' },
        icon(screen.state === 'system' ? 'home' : 'console'),
        el('span', { class: 'muted', text: 'On the PS5' }),
        el('strong', { 'aria-live': 'polite', text: onScreen })) : null,
      data.seats ? null : el('p', { class: 'old-host', text: 'This host doesn\'t report who plays as what yet. A newer ProsperoSunshine '
        + 'shows here which stream\'s controller plays as which profile, and how each connection does.' })),
    alerts.length ? alertsBlock(data, alerts) : null,
    data.seats ? passCard(data) : null,
    data.seats ? profilesCard(data) : null,
    el('div', { class: 'card', 'data-key': 'streams' },
      el('h2', { text: 'Streams' }),
      streams.length ? el('ul', { class: 'list' }, ...streams.map((s) => streamCard(data, s)))
        : el('p', { class: 'muted', text: 'Nobody is streaming.' })),
    data.seats ? watchingCard(data, c.watchers) : null,
  ].filter(Boolean);
  const body = $('players-body');
  morphChildren(body, el('div', {}, ...cards));
  loadPictures(body);
}

function flashPlayers(key) {
  playersFlash.key = key;
  playersFlash.until = Date.now() + 2500;
  const item = [...$('players-body').querySelectorAll('[data-key]')].find((n) => n.dataset.key === key);
  if (!item) return;
  item.classList.add('flash');
  item.scrollIntoView({ block: 'center', behavior: reducedMotion() ? 'auto' : 'smooth' });
  setTimeout(() => item.classList.remove('flash'), 2500);
}

async function releasePads(uuid) {
  const who = nameOf(lastOverview || {}, uuid);
  if (!confirm(`Take ${who}'s controller off the console? Its stream goes on, and the controller comes back at its next button press.`)) return;
  try {
    const result = await api('/api/streams/release-pads', { uuid });
    await refreshAfterChange();
    // Some of a device's controllers may have gone and some not: the console refused to remove those, and they are still
    // on it as they were.
    const refused = Number(result && result.refused) || 0;
    if (refused > 0) notice(`The console didn't remove ${refused} of ${who}'s controllers: still on the console. Try again.`, true, true);
    else notice(`${who}'s controller is off the console. It comes back at its next button press.`);
    keepPlayersFocus(uuid);
  } catch (e) { failed(e); }
}

// The button that was pressed may be gone once the view shows the change (a problem solved): the focus goes to the stream
// it was about, or to the view's heading, rather than to the start of the page.
function keepPlayersFocus(uuid) {
  const active = document.activeElement;
  if (currentTab !== 'players' || (active && active !== document.body && active.isConnected)) return;
  const card = [...$('players-body').querySelectorAll('[data-key]')].find((n) => n.dataset.key === `stream:${uuid}`);
  const target = (card && card.querySelector('button')) || $('players-body').querySelector('h2');
  if (target) target.focus();
}

$('players-body').addEventListener('click', (event) => {
  const button = event.target.closest('button[data-act]');
  if (!button || !lastOverview) return;
  const uuid = button.dataset.uuid;
  const act = button.dataset.act;
  if (act === 'release') releasePads(uuid);
  else if (act.startsWith('pass-')) passAnswer(act.slice(5), uuid);
  else if (act === 'end') {
    endStream(streamOf(lastOverview, uuid) || { uuid, name: nameOf(lastOverview, uuid) }).then(() => keepPlayersFocus(uuid));
  }
  else if (act === 'stream') flashPlayers(`stream:${uuid}`);
  else if (act === 'device') showDevice(uuid);
});

// Devices whose badge explanation is open, kept while the list refreshes.
const whyOpen = new Set();

// The device a stream card led to: Devices scrolls to it and marks it for a moment, also across a refresh.
let highlight = { uuid: null, until: 0 };

function showDevice(uuid) {
  highlight = { uuid, until: Date.now() + 2500 };
  selectTab('devices');
  const item = [...$('devices').children].find((li) => li.dataset.uuid === uuid);
  if (!item) return;
  item.classList.add('flash');
  item.scrollIntoView({ block: 'center', behavior: reducedMotion() ? 'auto' : 'smooth' });
  setTimeout(() => item.classList.remove('flash'), 2500);
}

// Why a device is risky or trusted, under it, with the button that trusts it or stops trusting it.
function explanation(d, profiles) {
  // Only a device that can play as any profile can be trusted; a spectator's badge just explains.
  const box = el('div', { class: `why ${profiles.badgeClass}` },
    el('span', { text: profiles.why }),
    profiles.trusted === undefined ? null : el('button', { type: 'button', class: profiles.trusted ? 'ghost' : 'primary',
      text: profiles.trusted ? 'Stop trusting' : 'I trust this device', onclick: () => setTrust(d, !profiles.trusted) }));
  box.hidden = !whyOpen.has(d.uuid);
  return box;
}

// The question before a device is trusted: from its badge, where it plays as any profile already, and from the profiles
// dialog, where choosing "Can choose freely" is what makes it so (editProfiles).
function confirmTrust(d, choosing = false) {
  return confirm(`Trust ${d.name || d.uuid}? It ${choosing ? 'will play' : 'keeps playing'} as any profile on the console, yours `
    + 'included. Devices shows it as Trusted, the risky setup notice leaves it out, and it sees the apps hidden in Apps.');
}

async function setTrust(d, trusted) {
  const name = d.name || d.uuid;
  if (trusted && !confirmTrust(d)) return;
  try {
    await api('/api/devices/trust', { uuids: [d.uuid], trusted });
    notice(trusted ? `${name} is trusted.` : `${name} is no longer trusted.`);
    refreshAfterChange();
  } catch (e) { failed(e); }
}

// A badge that explains itself: a tap shows or hides the reason under the device.
function explainedBadge(d, profiles, why) {
  const badge = el('button', { type: 'button', class: `badge ${profiles.badgeClass}`, text: profiles.badge,
    title: 'Why?', 'aria-expanded': String(!why.hidden) });
  badge.addEventListener('click', () => {
    why.hidden = !why.hidden;
    badge.setAttribute('aria-expanded', String(!why.hidden));
    if (why.hidden) whyOpen.delete(d.uuid); else whyOpen.add(d.uuid);
  });
  return badge;
}

// "Follow the output's size" (src/control/device_follow_size.hpp): when a game takes 1440p or 4K away (120 Hz), the device's
// stream goes on at 1080p instead of ending. Off by default, as some clients break on a size change mid-stream.
const followHelp = 'Go on at 1080p when the console takes 4K away (120 Hz games). Some clients can\'t follow a size change: '
  + 'Moonlight on Windows shows a broken picture.';

function followSwitch(d, followDefault) {
  const on = d.follow_size ?? followDefault;
  const input = el('input', { type: 'checkbox' });
  input.checked = on;
  input.addEventListener('change', () => setFollowSize(d, input.checked, followDefault));
  return el('label', { class: 'check sub', title: followHelp },
    input, ` Follow the output's size${d.follow_size == null ? ' (default)' : ''}`);
}

async function setFollowSize(d, on, followDefault) {
  try {
    // Back to the default when it says the same: sunshine.conf's follow_output_size then counts for it again.
    await api('/api/devices/follow-size', { uuid: d.uuid, follow: on === followDefault ? 'unset' : on ? 'on' : 'off' });
    notice(on ? `${d.name || d.uuid} follows the output's size.`
      : `${d.name || d.uuid} keeps its size: its stream ends when the console takes the size away.`);
    refreshAfterChange();
  } catch (e) { failed(e); refresh(); }
}

function renderDevices(devices, streams = [], trusted = [], followDefault = false) {
  const list = $('devices');
  if (!devices.length) {
    list.replaceChildren(el('li', { class: 'empty', text: 'No device is paired yet.' }));
    return;
  }
  // A rename in progress keeps its field while the list refreshes.
  if (list.querySelector('input:not([type="checkbox"]):focus')) return;
  list.replaceChildren(...devices.map((d) => {
    const stream = streams.find((s) => s.uuid === d.uuid);
    const profiles = profilesOf(d.profiles, trusted.includes(d.uuid));
    const why = profiles.why ? explanation(d, profiles) : null;
    const flash = highlight.uuid === d.uuid && Date.now() < highlight.until;
    return el('li', { 'data-uuid': d.uuid, class: flash ? 'flash' : '' },
      el('div', { class: 'grow' },
        el('div', { class: 'title', text: d.name || d.uuid }),
        el('div', { class: 'sub', text: d.mode ? `last mode ${d.mode}` : 'not streamed yet' }),
        el('div', { class: 'sub', text: `Profiles: ${profiles.text}` }),
        followSwitch(d, followDefault)),
      why ? explainedBadge(d, profiles, why)
        : profiles.badge ? el('span', { class: `badge ${profiles.badgeClass}`, text: profiles.badge }) : null,
      d.streaming === '1' ? el('span', { class: 'badge live', text: 'streaming' }) : null,
      d.streaming === '1' ? el('button', { class: 'danger', text: 'End stream', 'aria-label': `End stream: ${d.name || d.uuid}`,
        onclick: () => endStream(stream || { uuid: d.uuid, name: d.name }) }) : null,
      el('button', { text: 'Profiles', 'aria-label': `Profiles: ${d.name || d.uuid}`,
        onclick: () => editProfiles(d, false, trusted.includes(d.uuid)) }),
      el('button', { text: 'Rename', 'aria-label': `Rename: ${d.name || d.uuid}`, onclick: () => rename(d) }),
      el('button', { class: 'danger', text: 'Unpair', 'aria-label': `Unpair: ${d.name || d.uuid}`, onclick: () => unpair(d) }),
      why);
  }));
}

// The risky setup notice, under the tabs on Overview: devices that can play as any profile on the console, those set to
// "Can choose freely" (every device paired before profiles existed) and those not set yet. Dismiss hides it until the page
// loads again; "Don't show again" makes it stop naming these devices, and nothing else: Devices still marks them Risky, and
// a device that turns risky later brings the notice back. Devices trusted under their badge in Devices are left out too.
let riskDismissed = false;
let noticedRisk = [];

function riskyDevices(devices) {
  return devices.filter((d) => d.profiles == null || d.profiles === 'free');
}

function renderRisk(devices, trusted, acknowledged) {
  const untrusted = riskyDevices(devices).filter((d) => !trusted.includes(d.uuid));
  noticedRisk = untrusted.filter((d) => !acknowledged.includes(d.uuid));
  const names = (list) => list.map((d) => d.name || d.uuid).join(', ');
  const n = noticedRisk.length;
  $('risk-text').textContent = n === 1
    ? `Risky setup: ${names(noticedRisk)} can play as any profile on this console, with its games and saves.`
    : `Risky setup: ${n} paired devices can play as any profile on this console, with its games and saves (${names(noticedRisk)}).`;
  $('risk').hidden = currentTab !== 'overview' || riskDismissed || n === 0;
  const note = $('devices-risk');
  note.hidden = untrusted.length === 0;
  note.textContent = untrusted.length === 1
    ? `${names(untrusted)} can play as any profile on this console. Choose its profiles to limit it, or tap its badge to trust it.`
    : `${untrusted.length} devices can play as any profile on this console (${names(untrusted)}). Choose their profiles to limit them, or tap a badge to trust that device.`;
}

$('risk-review').addEventListener('click', () => selectTab('devices'));
$('risk-dismiss').addEventListener('click', () => {
  riskDismissed = true;
  $('risk').hidden = true;
});
$('risk-never').addEventListener('click', async () => {
  const list = noticedRisk;
  if (!list.length) return;
  if (!confirm(`Stop warning about ${list.length === 1 ? 'this device' : `these ${list.length} devices`} here? `
    + 'They can still play as any profile on the console, with its games and saves, and Devices still marks them Risky. '
    + 'A device that becomes risky later is warned about again.')) return;
  try {
    await api('/api/risk/ack', { uuids: list.map((d) => d.uuid) });
    $('risk').hidden = true;
    notice('This notice won\'t show again for these devices.');
    refreshAfterChange();
  } catch (e) { failed(e); }
});

// Profiles: which console profiles a paired device may play as (src/control/device_profiles.hpp). The host keeps them as
// text: null (not set, which counts as "free"), "free", "none", or user ids and "guest" separated by commas.
let lastDevices = [];
let consoleUsers = null;  // [{id, name}], asked for once per page load, and again for a profile it doesn't have
let usersLoading = null;  // the request running, which every caller shares
let usersAskedAt = 0;

function loadUsers(again = false) {
  if (consoleUsers && !again) return Promise.resolve(consoleUsers);
  if (!usersLoading) {
    usersAskedAt = Date.now();
    usersLoading = api('/api/users').then((d) => { consoleUsers = d.users; return consoleUsers; })
      .finally(() => { usersLoading = null; });
  }
  return usersLoading;
}

// Whether Players names a profile the names don't have.
function unknownProfile(seats) {
  const ids = [...(seats.profiles || []).map((p) => p.id),
    ...(seats.pads || []).flatMap((p) => [p.as, p.seat])].filter((id) => id && id !== '-');
  return ids.some((id) => !consoleUsers.some((u) => u.id === id));
}

function userName(id) {
  if (!consoleUsers || (usersLoading && !consoleUsers.some((u) => u.id === id))) return `profile ${id}`;
  const user = consoleUsers.find((u) => u.id === id);
  return user ? (user.name || `profile ${id}`) : `profile ${id} (no longer on the console)`;
}

function parseProfiles(text) {
  if (text == null) return { set: false, free: false, users: [], guest: false };
  if (text === 'free') return { set: true, free: true, users: [], guest: false };
  if (text === 'none') return { set: true, free: false, users: [], guest: false };
  const items = text.split(',');
  return { set: true, free: false, users: items.filter((i) => i !== 'guest'), guest: items.includes('guest') };
}

function formatProfiles(p) {
  if (p.free) return 'free';
  const items = [...p.users, ...(p.guest ? ['guest'] : [])];
  return items.length ? items.join(',') : 'none';
}

// The line and badge the device list shows.
function profilesOf(text, trusted = false) {
  const p = parseProfiles(text);
  if (!p.set || p.free) {
    const line = p.set ? 'can choose any profile on the console'
      : 'not set yet, can choose any profile in Moonlight';
    const how = p.set
      ? 'Whoever holds this device can pick any profile on the console in Moonlight, yours included, and load, overwrite or delete its saves.'
      : 'Until its profiles are chosen, this device works as "Can choose freely": Moonlight shows a PS5 Screen for every profile on top of the games, and any can be picked, yours included.';
    if (trusted) return { text: line, badge: 'Trusted', badgeClass: 'trusted', trusted: true, why: `You trust this device: it also sees the apps hidden in Apps. ${how}` };
    return { text: line, badge: p.set ? 'Risky' : 'profiles not set', badgeClass: p.set ? 'risky' : 'unset', trusted: false,
      why: `${how} Choose its profiles to limit it, or trust it if it's yours.` };
  }
  // A stored guest does nothing yet (Quick Play is coming later). Profiles that reach the console's menus say so.
  const names = p.users.map((id) => (lastMenus && lastMenus.includes(id) ? `${userName(id)} (menus)` : userName(id)));
  if (!names.length) return { text: 'none, it can watch but its controllers don\'t join', badge: 'Spectator', badgeClass: 'spectator',
    why: 'This device can only watch: its controllers don\'t join and its keyboard doesn\'t reach the console. Tick a profile in Profiles so it can play.' };
  return { text: names.join(', '), badge: null };
}

function profilesSummary(form) {
  const free = form.querySelector('input[name="profiles-mode"][value="free"]').checked;
  const ticked = [...form.querySelectorAll('#profiles-list input:checked')];
  const box = $('profiles-summary');
  box.classList.toggle('risky', free);
  // The profiles to tick belong to "Only these profiles": a free choice has none, and what was ticked stays for a way back.
  $('profiles-list').hidden = free;
  const names = ticked.filter((i) => i.value !== 'guest').map((i) => i.dataset.label);
  if (free) {
    box.textContent = 'Anyone using this device can play as any profile on this console, picked in Moonlight, or as the console\'s own user from a game. Choose this only for a device you trust as much as the console itself.';
  } else if (!names.length) {
    box.textContent = 'No profile: this device can watch, but its controllers don\'t join the game.';
  } else if (names.length === 1) {
    box.textContent = `Its first controller plays as ${names[0]}. A further controller doesn't join.`;
  } else {
    box.textContent = `Moonlight shows a PS5 Screen for each of ${names.join(', ')}: the first controller plays as the one picked, `
      + 'and each further one as the next of them that is free (or where it last switched to). A controller beyond them doesn\'t join.';
  }
}

// A console profile as a row to tick: its picture (a blank circle without one) and its name.
function profileRow(u, checked) {
  const input = el('input', { type: 'checkbox', value: u.id });
  input.dataset.label = u.name || `profile ${u.id}`;
  input.checked = checked;
  const picture = el('img', { class: 'avatar', src: `/api/users/${u.id}/picture`, alt: '', loading: 'lazy',
    onerror: () => picture.replaceWith(el('span', { class: 'avatar blank', 'aria-hidden': 'true' })) });
  return { input, row: el('label', {}, input, picture, el('span', { text: u.name || `profile ${u.id}` })) };
}

// Opens the profiles dialog for a device; after a pairing, "Decide later" leaves them unset. "Can choose freely" is for
// a device its owner trusts: choosing it asks, as the device's badge would (confirmTrust), and saving it marks the device
// trusted. A no goes back to "Only these profiles" with what was ticked there.
async function editProfiles(device, afterPairing = false, trusted = false) {
  let users;
  try { users = await loadUsers(); } catch (e) { failed(e); return; }
  const dialog = $('profiles-dialog');
  const form = $('profiles-form');
  const current = parseProfiles(device.profiles);
  $('profiles-title').textContent = afterPairing ? `${device.name || 'The new device'} is paired` : `Profiles of ${device.name || device.uuid}`;
  $('profiles-text').textContent = afterPairing
    ? 'Which console profiles does this device play as? You can change this later in Devices.'
    : 'Which console profiles does this device play as?';
  // Guest first, but not yet: the host can't add a Quick Play guest without the console's question, and that question
  // lets whoever answers it pick any profile, also one someone at the console is playing on, so the host never brings
  // it up. Kept in view so it's known to be coming; a device's stored "guest" is kept and does nothing until then.
  const guest = el('input', { type: 'checkbox', value: 'guest', disabled: '' });
  guest.dataset.label = 'Guest (Quick Play)';
  guest.checked = false;
  const blank = () => el('span', { class: 'avatar blank', 'aria-hidden': 'true' });
  const rows = [el('label', { class: 'later' }, guest, blank(), el('span', {}, 'Guest (Quick Play) ',
    el('span', { class: 'muted', text: 'a one-time guest, no savegames are kept. Coming later: for now, create up to ' +
      'four guest profiles on the console, one per controller, and tick them below' })))];
  rows.push(...users.map((u) => profileRow(u, current.users.includes(u.id)).row));
  $('profiles-list').replaceChildren(...rows);
  const listOption = form.querySelector('input[name="profiles-mode"][value="list"]');
  const freeOption = form.querySelector('input[name="profiles-mode"][value="free"]');
  (current.free ? freeOption : listOption).checked = true;
  $('profiles-later').textContent = afterPairing ? 'Decide later' : 'Cancel';
  profilesSummary(form);
  // Asked once per dialog, and not for a device that is trusted already.
  let trustAccepted = trusted;
  const confirmFree = () => {
    if (!freeOption.checked || trustAccepted) return true;
    trustAccepted = confirmTrust(device, true);
    if (trustAccepted) return true;
    listOption.checked = true;
    profilesSummary(form);
    listOption.focus();
    return false;
  };
  form.onchange = () => {
    profilesSummary(form);
    confirmFree();
  };
  // A device that was free but not trusted reaches Save without touching the choice.
  form.onsubmit = (event) => {
    if (event.submitter?.value === 'save' && !confirmFree()) event.preventDefault();
  };
  dialog.returnValue = '';
  const answer = await new Promise((resolve) => {
    dialog.addEventListener('close', () => resolve(dialog.returnValue), { once: true });
    dialog.showModal();
  });
  if (answer !== 'save') {
    if (afterPairing) notice('The profiles are not set yet: until then this device can play as any profile, picked in Moonlight.');
    return;
  }
  const free = freeOption.checked;
  if (free && !trustAccepted) return;
  const ticked = free ? [] : [...form.querySelectorAll('#profiles-list input:checked')].map((i) => i.value);
  const profiles = formatProfiles({ free, users: ticked.filter((v) => v !== 'guest'), guest: ticked.includes('guest') });
  let saved = false;
  try {
    await api('/api/devices/profiles', { uuid: device.uuid, profiles });
    saved = true;
    // The profiles first: only a device that plays as any profile can be trusted.
    if (free && !trusted) await api('/api/devices/trust', { uuids: [device.uuid], trusted: true });
    notice(free && !trusted ? 'The profiles were saved, and the device is trusted.' : 'The profiles were saved.');
    refreshAfterChange();
  } catch (e) {
    if (!saved) { failed(e); return; }
    refreshAfterChange();
    notice(`The profiles were saved, but the device couldn't be marked trusted: ${e.message || String(e)}`, true);
  }
}

// The console's menus: which profiles reach them from Moonlight (src/control/menu_access.hpp). null while not chosen: the
// host's controller has PS and Create, as before. On a device with profiles of its own, a controller playing as another
// profile has neither, and while no game is in front its buttons wait; that device gets "PS5 Screen" only with one of them.
let lastMenus = null;

function renderMenus(menus) {
  const box = $('menus-state');
  box.classList.toggle('risky', menus == null);
  if (menus == null) {
    box.textContent = 'Not chosen yet: as before, the host\'s controller has PS and Create whichever profile it plays as, '
      + 'and every device gets "PS5 Screen".';
  } else if (!menus.length) {
    box.textContent = 'No profile: controllers of devices with profiles of their own have no PS or Create, and those devices '
      + 'don\'t get "PS5 Screen".';
  } else {
    box.textContent = `PS, Create and "PS5 Screen" for ${menus.map(userName).join(', ')}. Every other profile only plays games.`;
  }
}

function menusSummary(form) {
  const unset = form.querySelector('input[name="menus-mode"][value="unset"]').checked;
  const names = [...form.querySelectorAll('#menus-list input:checked')].map((i) => i.dataset.label);
  $('menus-list').classList.toggle('off', unset);
  const box = $('menus-summary');
  box.classList.toggle('risky', unset);
  if (unset) {
    box.textContent = 'Whoever holds the host\'s controller reaches the console\'s menus, also a friend whose controller came first.';
  } else if (!names.length) {
    box.textContent = 'No controller of a device with profiles of its own reaches the console\'s menus. Devices that can '
      + 'choose freely keep the host\'s rule.';
  } else {
    box.textContent = `Only ${names.join(', ')} reach the console's menus from a device with profiles of its own. Every `
      + 'other profile plays games only.';
  }
}

async function editMenus() {
  let users;
  try { users = await loadUsers(); } catch (e) { failed(e); return; }
  const dialog = $('menus-dialog');
  const form = $('menus-form');
  const current = lastMenus;
  $('menus-list').replaceChildren(...users.map((u) => {
    const { input, row } = profileRow(u, !!current && current.includes(u.id));
    // As in the profiles dialog: a profile ticked while "As before" is on switches to "Only these profiles" with it ticked.
    input.addEventListener('click', () => {
      if (!form.querySelector('input[name="menus-mode"][value="unset"]').checked) return;
      input.checked = true;
      form.querySelector('input[name="menus-mode"][value="list"]').checked = true;
      menusSummary(form);
    });
    return row;
  }));
  form.querySelector(`input[name="menus-mode"][value="${current == null ? 'unset' : 'list'}"]`).checked = true;
  menusSummary(form);
  form.onchange = () => menusSummary(form);
  dialog.returnValue = '';
  const answer = await new Promise((resolve) => {
    dialog.addEventListener('close', () => resolve(dialog.returnValue), { once: true });
    dialog.showModal();
  });
  if (answer !== 'save') return;
  const unset = form.querySelector('input[name="menus-mode"][value="unset"]').checked;
  const ticked = [...form.querySelectorAll('#menus-list input:checked')].map((i) => i.value);
  const profiles = unset ? 'unset' : ticked.length ? ticked.join(',') : 'none';
  try {
    await api('/api/menus', { profiles });
    notice('Saved. It counts within a second, also for streams running now.');
    refreshAfterChange();
  } catch (e) { failed(e); }
}
$('menus-edit').addEventListener('click', editMenus);

// Ending a stream lets the device connect again right away; unpairing as well keeps it out until it pairs with a PIN.
// One dialog with three answers: 'unpair', 'end', or null for Cancel (also Esc).
function askEndStream(who) {
  const dialog = $('end-dialog');
  const question = `End the stream to ${who}? The game and other streams go on.`;
  if (typeof dialog.showModal !== 'function') {  // a browser without <dialog>
    if (!confirm(question)) return Promise.resolve(null);
    return Promise.resolve(confirm(`Also unpair ${who}, so it can't connect again without a new PIN?\n\nOK: end and unpair. Cancel: only end the stream.`) ? 'unpair' : 'end');
  }
  $('end-text').textContent = question;
  dialog.returnValue = '';
  return new Promise((resolve) => {
    dialog.addEventListener('close', () => resolve(dialog.returnValue || null), { once: true });
    dialog.showModal();
    $('end-only').focus();
  });
}

async function endStream(stream) {
  const who = stream.name || stream.address || 'this device';
  const choice = await askEndStream(who);
  if (!choice) return;
  const alsoUnpair = choice === 'unpair';
  try {
    await api(alsoUnpair ? '/api/devices/unpair' : '/api/streams/end', { uuid: stream.uuid });
    await refreshAfterChange();
    notice(alsoUnpair ? 'The stream was ended and the device unpaired.' : 'The stream was ended.');
  } catch (e) { failed(e); }
}

async function denyPairing(pairing) {
  if (!confirm(`Deny the pairing request from ${pairing.name || 'Moonlight'}${pairing.address ? ` (${pairing.address})` : ''}?`)) return;
  try {
    await api('/api/pin/cancel', { id: pairing.id });
    notice('The pairing request was denied.');
    refreshAfterChange();
  } catch (e) { failed(e); }
}

async function rename(device) {
  const name = prompt('New name for this device:', device.name);
  if (name === null || !name.trim() || name.trim() === device.name) return;
  try {
    await api('/api/devices/rename', { uuid: device.uuid, name: name.trim() });
    notice('The device was renamed.');
    refreshAfterChange();
  } catch (e) { failed(e); }
}

async function unpair(device) {
  if (!confirm(`Unpair ${device.name || device.uuid}? A running stream of it ends, and it has to pair again with a PIN to stream.`)) return;
  try {
    await api('/api/devices/unpair', { uuid: device.uuid });
    notice('The device was unpaired.');
    refreshAfterChange();
  } catch (e) { failed(e); }
}

$('pin-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  if (pairingBusy || !pairingId) return;
  const body = { id: pairingId, pin: $('pin').value.trim(), name: $('pin-name').value.trim() };
  pairingBusy = true;
  $('pair-submit').disabled = true;
  // The new device is the one that wasn't paired before: its profiles are asked for right away.
  const before = new Set(lastDevices.map((d) => d.uuid));
  try {
    await api('/api/pin', body);
    if (body.id === pairingId) resetPairing();
    notice('Paired.');
    const data = await api('/api/overview');
    lastDevices = data.devices;
    refreshAfterChange();
    const added = data.devices.filter((d) => !before.has(d.uuid));
    if (added.length === 1) editProfiles(added[0], true);
  } catch (e) {
    if (e instanceof HttpError && e.status === 401) return;
    if (body.id === pairingId) $('pin').value = '';
    if (e instanceof HttpError && e.message === 'pairing failed')
      notice('Pairing failed. Request a new PIN in Moonlight and check the selected device.', true);
    else failed(e);
    refreshAfterChange();
  } finally {
    pairingBusy = false;
    selectPairing(pairingId);
  }
});

// Settings. The host sends the groups in the app's order with its captions, and each option names its group; nothing of that
// is written down here.
let settings = [];
async function loadSettings() {
  try {
    const data = await api('/api/settings');
    settings = data.options;
    $('settings').replaceChildren(...settingGroups(data.groups || [], settings));
  } catch (e) { failed(e); }
}

function settingGroups(groups, options) {
  const known = new Set(groups.map((g) => g.id));
  const all = options.some((o) => !known.has(o.group)) ? [...groups, { id: 'other', caption: 'OTHER', note: '' }] : groups;
  return all.map((group) => {
    const members = options.filter((o) => (group.id === 'other' ? !known.has(o.group) : o.group === group.id));
    if (!members.length) return null;
    const heading = el('h3', { class: 'group', id: `group-${group.id}`, text: group.caption });
    return el('section', { class: 'group-block', 'aria-labelledby': heading.id },
      heading,
      group.note ? el('p', { class: 'muted group-note', text: group.note }) : null,
      el('div', { class: 'group-body' }, ...members.map(settingRow)));
  }).filter(Boolean);
}

function settingRow(option) {
  const id = `setting-${option.key}`;
  const helpId = `help-${option.key}`;
  let control;
  if (option.app_only) {
    // An Experimental firmware switch: its state as the app words it, changed in the app (the host refuses it here).
    control = el('span', { class: 'state', id }, el('span', { class: 'sr-only', text: `${option.label}: ` }), option.state);
  } else if (option.kind === 'toggle') {
    control = el('input', { id, type: 'checkbox' });
    control.checked = option.value === '1';
  } else if (option.kind === 'choice') {
    control = el('select', { id },
      el('option', { value: '', text: `Default (${option.default})` }),
      ...option.choices.map((c) => el('option', { value: c.value, text: c.label })));
    // A value written by hand that the list doesn't offer stays as it is unless changed here.
    if (option.value != null && !option.choices.some((c) => c.value === option.value)) {
      control.append(el('option', { value: option.value, text: `${option.value} (set by hand)` }));
    }
    control.value = option.value ?? '';
  } else if (option.kind === 'number') {
    control = el('input', { id, type: 'number', min: option.min, max: option.max, step: option.step,
      placeholder: `Default: ${option.default}` });
    control.value = option.value ?? '';
  } else {
    control = el('input', { id, maxlength: '63', placeholder: `Default: ${option.default}` });
    control.value = option.value ?? '';
  }
  if (!option.app_only) control.setAttribute('aria-describedby', helpId);
  return el('div', { class: `setting${option.locked ? ' locked' : ''}` },
    option.app_only ? el('div', { class: 'title', text: option.label }) : el('label', { for: id, class: 'title', text: option.label }),
    el('div', { class: 'help', id: helpId, text: option.help }),
    el('div', { class: 'control' }, control,
      option.kind === 'toggle' && !option.app_only ? el('span', { class: 'default', text: `Default: ${option.default}` }) : null,
      option.app_only && !option.locked ? el('span', { class: 'app-note', text: 'Changed in the app on the console.' }) : null));
}

function settingValues() {
  const values = {};
  for (const option of settings) {
    if (option.app_only) continue;  // shown, not changed here
    const control = $(`setting-${option.key}`);
    if (option.kind === 'toggle') values[option.key] = control.checked ? '1' : null;
    else values[option.key] = control.value.trim() === '' ? null : control.value.trim();
  }
  return values;
}

async function saveSettings(restartAfter) {
  try {
    await api('/api/settings', { values: settingValues() });
    showPending(true);
    if (restartAfter || confirm('Saved. The host reads its settings when it starts, except those under Controller, which apply within seconds.\n\nRestart the host now to apply the others? Running streams end.')) {
      await restartHost(true);
    } else {
      notice('Saved. The settings apply when the host starts again.');
    }
  } catch (e) { failed(e); }
}

// The banner stays while sunshine.conf differs from what the running host read at its start.
let wasPending = null;
function showPending(pending) {
  $('pending').hidden = !pending;
  // Said when it appears after the page was up, not when the page loads with it.
  if (pending && wasPending === false) announce('Saved settings are not applied yet: the host reads them when it starts.');
  wasPending = !!pending;
}
$('pending-restart').addEventListener('click', () => restartHost(false));

$('settings-form').addEventListener('submit', (event) => {
  event.preventDefault();
  saveSettings(false);
});
$('save-restart').addEventListener('click', () => saveSettings(true));

// Restart: the host hands a small helper to the ELF loader and stops; once it is gone, the helper starts it again.
async function restartHost(asked) {
  if (!asked && !confirm('Restart the host? Running streams end.')) return;
  try {
    await api('/api/restart', {});
  } catch (e) { failed(e); return; }
  stopPolling();
  notice('The host is restarting…', false, true);
  const started = Date.now();
  await new Promise((resolve) => setTimeout(resolve, 6000));
  while (Date.now() - started < 60000) {
    try {
      await api('/api/session');
      break;
    } catch (e) {
      if (e instanceof HttpError && e.status === 401) return;  // back, with the sessions of the old run gone
      await new Promise((resolve) => setTimeout(resolve, 2000));
    }
  }
  notice('The host is back.');
  selectTab(currentTab);
}
$('restart').addEventListener('click', () => restartHost(false));

// Apps: which installed titles devices that aren't trusted don't see (issue 36). Trusted with every app is a device trusted
// in Devices that still plays as any profile, as the host counts it (src/apps/app_access.hpp).
function trustedWithApps(d, trusted) {
  const p = parseProfiles(d.profiles);
  return trusted.includes(d.uuid) && (!p.set || p.free);
}

function renderAppsTrusted(devices, trusted) {
  const box = $('apps-trusted');
  const devicesLink = (text) => el('button', { type: 'button', class: 'inline-link', text, onclick: () => selectTab('devices') });
  const names = devices.filter((d) => trustedWithApps(d, trusted));
  if (!names.length) {
    box.replaceChildren('No device is trusted yet, so a hidden app is hidden from every device. Trust yours under its badge in ',
      devicesLink('Devices'), '.');
    return;
  }
  const links = names.flatMap((d, i) => [i ? ', ' : null,
    el('button', { type: 'button', class: 'inline-link', text: d.name || d.uuid, onclick: () => showDevice(d.uuid) })]);
  box.replaceChildren('Trusted, sees every app: ', ...links.filter((n) => n != null),
    '. A trusted device limited to some profiles later counts as not trusted here. Change trust in ', devicesLink('Devices'), '.');
}

function renderApps(apps) {
  const list = $('apps');
  if (!apps.length) {
    list.replaceChildren(el('li', { class: 'empty', text: 'No game or app is installed.' }));
    return;
  }
  const sorted = [...apps].sort((a, b) => (a.name || '\uffff').localeCompare(b.name || '\uffff') || a.id.localeCompare(b.id));
  list.replaceChildren(...sorted.map((app) => {
    const hidden = app.state === 'hidden';
    return el('li', {},
      el('div', { class: 'grow' },
        el('div', { class: 'title', text: app.name || app.id }),
        el('div', { class: 'sub', text: app.name ? app.id : `${app.id}, not installed any more` })),
      hidden ? el('span', { class: 'badge risky', text: 'hidden' }) : null,
      el('button', { type: 'button', class: hidden ? '' : 'primary', text: hidden ? 'Show to all' : 'Hide',
        'aria-label': `${hidden ? 'Show to all' : 'Hide'}: ${app.name || app.id}`,
        title: hidden ? 'Every device sees it again' : 'Only trusted devices see it',
        onclick: () => setAppHidden(app, !hidden) }));
  }));
}

// Keyboard and mouse: the profile each installed game gets (docs/keyboard-profiles.md). The host writes a choice into
// keyboard_profiles.txt, where the player's own profiles live too, and the keyboard pad takes it at its next look at the
// game in front (at most every two seconds, while keys or mouse are in use).
const profileLabel = (name) => name.charAt(0).toUpperCase() + name.slice(1);
const profileFrom = { list: 'chosen here', title_id: 'title map', store_concept: 'title map', name: 'title map', default: 'default profile' };

function renderKeyboard(k) {
  const settingsLink = el('button', { type: 'button', class: 'inline-link', text: 'Settings', onclick: () => selectTab('settings') });
  const parts = [];
  if (!k.pad) parts.push('Keyboard and mouse as a controller is off (keyboard_mouse_pad = 0 in sunshine.conf): these choices count once it is on again. ');
  parts.push(`Default profile: ${profileLabel(k.default)}. Keys by game: ${k.by_game ? 'on' : 'off'}. Both are in `, settingsLink, '.');
  if (k.problems) parts.push(` keyboard_profiles.txt has ${k.problems} line${k.problems === 1 ? '' : 's'} the host can't read; sunshine.log names ${k.problems === 1 ? 'it' : 'them'}.`);
  $('keyboard-state').replaceChildren(...parts);
  const list = $('keyboard-titles');
  if (!k.titles.length) {
    list.replaceChildren(el('li', { class: 'empty', text: 'No game or app is installed.' }));
    return;
  }
  const sorted = [...k.titles].sort((a, b) => (a.name || '\uffff').localeCompare(b.name || '\uffff') || a.id.localeCompare(b.id));
  list.replaceChildren(...sorted.map((t) => {
    const select = el('select', { 'aria-label': `Keyboard profile for ${t.name || t.id}` },
      el('option', { value: '', text: `Automatic: ${profileLabel(t.auto)} (${profileFrom[t.auto_from] || t.auto_from})` }),
      ...k.profiles.map((p) => el('option', { value: p, text: profileLabel(p) })),
      ...k.own.map((p) => el('option', { value: p, text: `${p} (your own)` })));
    select.value = t.named || '';
    select.addEventListener('change', () => setKeyboardProfile(t, select.value || null));
    return el('li', {},
      el('div', { class: 'grow' },
        el('div', { class: 'title', text: t.name || t.id }),
        el('div', { class: 'sub', text: t.id })),
      select);
  }));
}

async function loadApps() {
  try {
    const [apps, overview, keyboard] = await Promise.all([api('/api/apps'), api('/api/overview'), api('/api/keyboard')]);
    renderAppsTrusted(overview.devices, overview.trusted || []);
    renderApps(apps.apps);
    renderKeyboard(keyboard);
  } catch (e) { failed(e); }
}

async function setKeyboardProfile(title, profile) {
  try {
    await api('/api/keyboard/title', { id: title.id, profile });
    notice(profile ? `${title.name || title.id} plays with ${profileLabel(profile)} on a keyboard.` : `${title.name || title.id} plays with its automatic profile on a keyboard.`);
    loadApps();
  } catch (e) { failed(e); loadApps(); }
}

async function setAppHidden(app, hidden) {
  try {
    await api('/api/apps/hidden', { id: app.id, hidden });
    notice(hidden ? `${app.name || app.id} is hidden from devices that aren't trusted.` : `Every device sees ${app.name || app.id} again.`);
    loadApps();
  } catch (e) { failed(e); }
}

// Logs. The view is the file as it is; the filter changes only what is shown here, never what a download holds.
let logText = '';
const levelRank = { verbose: 0, debug: 1, info: 2, warning: 3, error: 4, fatal: 5 };
// Sunshine's line: "[2026-11-10 18:01:16.309]: Debug: text". host_diag.log has no levels.
const levelPattern = /^\[[^\]]*\]: (Verbose|Debug|Info|Warning|Error|Fatal): /;

// The lines of `text` to show: those containing `needle` (any case), and where the file has levels those at `minLevel` or above.
// A line without a level (the rest of a dump) belongs to the entry before it and follows its level. { shown, total, leveled }.
function filterLog(text, needle, minLevel) {
  const lines = text.split('\n');
  if (lines.length && lines[lines.length - 1] === '') lines.pop();
  const wanted = needle.trim().toLowerCase();
  const min = minLevel ? levelRank[minLevel] : -1;
  let rank = 99;  // lines before the first level are kept
  let leveled = false;
  const shown = [];
  for (const line of lines) {
    const found = levelPattern.exec(line);
    if (found) {
      rank = levelRank[found[1].toLowerCase()];
      leveled = true;
    }
    if (rank < min) continue;
    if (wanted && !line.toLowerCase().includes(wanted)) continue;
    shown.push(line);
  }
  return { shown, total: lines.length, leveled };
}

function renderLog() {
  const box = $('log');
  const filter = $('log-filter').value;
  const { shown, total, leveled } = filterLog(logText, filter, $('log-level').value);
  $('log-level').hidden = !leveled;
  if (!leveled) $('log-level').value = '';
  const filtering = filter.trim() !== '' || $('log-level').value !== '';
  box.textContent = !logText ? '(empty)' : shown.length ? shown.join('\n') : '(no line matches)';
  $('log-count').textContent = !logText ? '' : filtering ? `${shown.length} of ${total} lines shown` : `${total} lines`;
  box.scrollTop = box.scrollHeight;
}

async function loadLog() {
  const file = $('log-file').value;
  const report = file === 'report';
  const path = report ? '/api/diagnostics' : `/api/logs?file=${file}`;
  // The report is masked already. A log is offered masked first (the one to post) and raw second (what the host wrote).
  const name = { report: 'diagnostics.txt', diag: 'host_diag', sunshine: 'sunshine' }[file];
  $('log-download').href = path;
  $('log-download').download = report ? name : `${name}.log`;
  $('log-download').textContent = report ? 'Download' : 'Download raw';
  $('log-download-masked').href = `${path}&masked=1`;
  $('log-download-masked').download = `${name}.masked.log`;
  $('log-download-masked').hidden = report;
  $('log-hint').hidden = report;
  $('report-hint').hidden = !report;
  try {
    logText = await api(path);
    renderLog();
  } catch (e) { failed(e); }
}
$('log-file').addEventListener('change', loadLog);
$('log-refresh').addEventListener('click', loadLog);
let filterTimer = null;
$('log-filter').addEventListener('input', () => {
  clearTimeout(filterTimer);
  filterTimer = setTimeout(renderLog, 200);
});
$('log-level').addEventListener('change', renderLog);

document.addEventListener('visibilitychange', () => { if (!document.hidden && pollTimer) refresh(); });

// Start: signed in already (a cookie from before), or the login.
api('/api/session').then((s) => { showApp(); showPending(s.settings_pending); },
  (e) => { if (!(e instanceof HttpError && e.status === 401)) showLogin(); });
