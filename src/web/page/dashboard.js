// SPDX-License-Identifier: GPL-3.0-only
// Only fixed interface strings go through this dictionary. Console and device names are untrusted text.
'use strict';
const monitorStrings = {
  audio: ['Audio activity', 'Audioaktivität', '音频活动'],
  audioHelp: ['Recent source levels (RMS). A silent channel may still be available.',
    'Aktuelle Quellpegel (RMS). Auch ein stummer Kanal kann verfügbar sein.', '近期源声道电平（RMS）。静音声道仍可能可用。'],
  counts: ['Captured / requested channels', 'Aufgenommene / angeforderte Kanäle', '采集 / 请求声道数'],
  haptics: ['Haptics', 'Haptik', '触觉反馈'],
  hapticHelp: ['Totals since host startup. Sent blocks cover 5 ms each. Only the client can confirm playback.',
    'Summen seit Hoststart. Jeder gesendete Block umfasst 5 ms. Nur der Client kann die Wiedergabe bestätigen.',
    '自主机启动以来的总数。每个发送块为 5 毫秒。只有客户端才能确认播放。'],
  packets: ['Captured packets', 'Erfasste Pakete', '采集包'],
  activePackets: ['With signal', 'Mit Signal', '有信号'],
  blocks: ['Native blocks sent', 'Native Blöcke gesendet', '已发送原生块'],
  failures: ['Send failures', 'Sendefehler', '发送失败'],
  off: ['Off', 'Aus', '关闭'],
  native: ['Native', 'Nativ', '原生'],
  rumble: ['Rumble', 'Vibration', '振动'],
  idle: ['Idle', 'Inaktiv', '空闲'],
  waiting: ['Waiting for data', 'Warte auf Daten', '等待数据'],
  blocked: ['Blocked', 'Blockiert', '已阻止'],
  unavailable: ['Unavailable', 'Nicht verfügbar', '不可用'],
  waveform: ['Waveform', 'Wellenform', '波形'],
  ready: ['Ready to stream', 'Bereit zum Streamen', '串流就绪'],
  live: ['Streaming', 'Stream läuft', '正在串流'],
  stale: ['Waiting for host', 'Warte auf den Host', '等待主机响应'],
  system: ['PS5 home screen', 'PS5-Startbildschirm', 'PS5 主画面'],
  pair: ['Pair your first device', 'Erstes Gerät koppeln', '配对第一台设备'],
  steps: ['Add this console in Moonlight. Enter its PIN below, then select PS5 Screen in Moonlight.',
    'Füge die Konsole in Moonlight hinzu. Gib die PIN unten ein und wähle dann PS5 Screen in Moonlight.',
    '在 Moonlight 中添加此主机，在下方输入配对码，然后在 Moonlight 中选择 PS5 Screen。'],
  devices: ['Paired devices', 'Gekoppelte Geräte', '已配对设备'],
  streams: ['Streams', 'Streams', '串流'],
  firmware: ['Firmware', 'Firmware', '固件'],
  mode: ['Video mode', 'Videomodus', '视频模式'],
  sent: ['Sending', 'Senderate', '发送速率'],
  ping: ['Round trip', 'Paketlaufzeit', '往返延迟'],
  duration: ['Duration', 'Dauer', '时长'],
  unstable: ['Video capture stopped repeatedly. If the TV is in standby, try disabling HDMI-CEC on the TV or setting PS5 output to 1080p.',
    'Die Aufnahme ist mehrfach abgebrochen. Ist der Fernseher im Standby, versuche HDMI-CEC am Fernseher auszuschalten oder die PS5-Ausgabe auf 1080p zu stellen.',
    '视频采集多次中断。如果电视处于待机状态，请尝试关闭电视的 HDMI-CEC 或将 PS5 的输出设为 1080p。'],
  hapticBlocked: ["Vibration is blocked: the host stopped or crashed with the console's haptic channel open. It keeps the channel closed since then.",
    'Die Vibration ist gesperrt: Der Host wurde mit offenem Haptik-Kanal beendet oder ist abgestürzt. Seitdem bleibt der Kanal geschlossen.',
    '振动已被阻止：主机在触觉通道打开时停止或崩溃，此后该通道保持关闭。'],
  hapticFault: ["Vibration is blocked: a call into the console's haptic channel crashed. The host keeps the channel closed since then.",
    'Die Vibration ist gesperrt: Ein Aufruf des Haptik-Kanals der Konsole ist abgestürzt. Seitdem hält der Host den Kanal geschlossen.',
    '振动已被阻止：调用主机的触觉通道时发生崩溃，此后该通道保持关闭。'],
  hapticRestart: ['Vibration comes back when the host restarts.', 'Die Vibration kommt nach einem Neustart des Hosts zurück.', '主机程序重启后振动将恢复。'],
  hapticClear: ['Clear the block and try again', 'Sperre löschen und erneut versuchen', '解除阻止并重试'],
  hapticAsk: ['Clear the block? If the haptic channel crashes again, the running stream ends and the block comes back.',
    'Sperre löschen? Stürzt der Haptik-Kanal erneut ab, endet der laufende Stream und die Sperre kommt zurück.',
    '要解除阻止吗？如果触觉通道再次崩溃，正在进行的串流会结束，并会重新被阻止。'],
  hapticCleared: ['The block was cleared.', 'Die Sperre wurde gelöscht.', '已解除阻止。'],
  open: ['Test controller', 'Controller testen', '测试控制器'],
  heading: ['Controller test', 'Controller-Test', '控制器测试'],
  help: ['Hold each button briefly. These samples show the last input sent to the virtual controller. The game still receives it.',
    'Halte jede Taste kurz gedrückt. Die Anzeige zeigt die letzte Eingabe an den virtuellen Controller. Das Spiel erhält sie weiterhin.',
    '请短暂按住每个按键。此处显示发送到虚拟控制器的最近输入，游戏仍会收到操作。'],
  empty: ['Start a stream and use a controller in Moonlight.', 'Starte einen Stream und nutze einen Controller in Moonlight.', '请开始串流并在 Moonlight 中使用控制器。'],
  failed: ['Controller data unavailable', 'Controllerdaten nicht verfügbar', '无法获取控制器数据'],
  pad: ['Pad', 'Controller', '手柄'],
  peak: ['Peak', 'Maximum', '峰值'],
  last: ['Last input', 'Letzte Eingabe', '上次输入'],
};
function monitorText(key) {
  const language = document.documentElement.lang;
  return monitorStrings[key][language.startsWith('zh') ? 2 : language.startsWith('de') ? 1 : 0];
}

function monitorOffline() {
  $('setup-actions').hidden = true;
  $('monitor-state').textContent = monitorText('stale');
  $('monitor-state').classList.add('offline');
  $('monitor-title').textContent = '—';
  $('monitor-metrics').replaceChildren();
  $('capture-alert').hidden = true;
  $('haptic-block').hidden = true;
}

function updateMonitor(data) {
  const streams = data.streams;
  const setup = !streams.length && !data.devices.length;
  $('setup-actions').hidden = !setup;
  if (setup) {
    // Use the address that reached this page, with the streaming port instead of the HTTPS port.
    const host = location.hostname;
    const port = Number(data.host.port);
    $('setup-address').textContent = host && port > 0 && port !== 47989 ? host + ':' + port : host;
    $('setup-copy').hidden = !host;
  }
  $('monitor-state').classList.remove('offline');
  $('monitor-state').textContent = monitorText(streams.length ? 'live' : 'ready');
  $('monitor-title').textContent = setup ? monitorText('pair') : data.foreground?.state === 'title'
    ? data.foreground.name : data.foreground?.state === 'system' ? monitorText('system') : data.host.name || 'ProsperoSunshine';
  const metric = (name, value) => el('div', {}, el('dt', { text: monitorText(name) }), el('dd', { text: value }));
  const measured = (n, format) => n != null && n !== '' && Number.isFinite(Number(n)) && Number(n) >= 0 ? format(Number(n)) : '—';
  const panels = streams.map(s => el('div', { class: 'live-panel' },
    el('strong', { text: [s.name || s.address, s.codec, s.hdr === '1' ? 'HDR' : ''].filter(Boolean).join(' · ') }),
    el('dl', { class: 'metrics nums' }, metric('mode', s.mode),
      metric('sent', measured(s.sent_kbps, n => (n / 1000).toFixed(1) + ' Mbit/s')),
      metric('ping', measured(s.rtt_ms, n => n + ' ms')), metric('duration', duration(s.secs))),
    s.link ? linkGraph(s) : null));
  if (!streams.length) panels.push(setup ? el('p', { text: monitorText('steps') }) :
    el('dl', { class: 'metrics nums' }, metric('devices', data.devices.length), metric('streams', 0),
      metric('firmware', data.host.firmware)));
  const audio = data.status.audio;
  if (streams.length && audio && Array.isArray(audio.rms)) {
    const h = audio.haptics || {};
    const label = key => Object.hasOwn(monitorStrings, key) ? monitorText(key) : '—';
    const channels = audio.rms.slice(0, audio.source_channels).map((level, index) => {
      const value = Number.isFinite(level) ? Math.max(0, level) : 0;
      return el('span', { class: 'channel-level' }, '#' + index,
        el('meter', { min: 0, max: 1, value, 'aria-label': 'RMS ' + index }), value.toFixed(4));
    });
    panels.push(el('section', { class: 'live-panel' },
      el('strong', { text: monitorText('audio') }),
      el('p', { text: monitorText('counts') + ' · ' + audio.source_channels + ' / ' + audio.requested_channels }),
      el('div', { class: 'channel-levels nums' }, ...channels),
      el('p', { class: 'muted', text: monitorText('audioHelp') }),
      el('strong', { text: monitorText('haptics') + ' · ' + label(h.mode) + (h.mode === h.state ? '' : ' / ' + label(h.state)) }),
      el('dl', { class: 'metrics nums' }, metric('packets', h.packets ?? '—'), metric('activePackets', h.active_packets ?? '—'),
        metric('blocks', h.blocks_sent ?? '—'), metric('failures', h.send_failures ?? '—')),
      el('p', { class: 'muted', text: monitorText('hapticHelp') })));
  }
  $('monitor-metrics').replaceChildren(...panels);
  $('stream-card').hidden = !streams.length;
  $('capture-alert').hidden = !data.status.capture_unstable;
  if (data.status.capture_unstable && $('capture-alert').textContent !== monitorText('unstable'))
    $('capture-alert').textContent = monitorText('unstable');
  // Only while vibration is on: with it off, the block changes nothing. Without a reason the file is gone already, and only
  // the restart is missing.
  const haptics = (audio && audio.haptics) || {};
  const block = haptics.mode !== 'off' && haptics.block;
  $('haptic-block').hidden = !block;
  if (block) {
    const clearable = block.reason !== '-';
    const text = (!clearable ? [] : [monitorText(block.reason === 'fault' ? 'hapticFault' : 'hapticBlocked')])
      .concat(block.restart ? [monitorText('hapticRestart')] : []).join(' ');
    if ($('haptic-block-text').textContent !== text) $('haptic-block-text').textContent = text;
    $('haptic-clear').hidden = !clearable;
    $('haptic-clear').textContent = monitorText('hapticClear');
  }
  $('test-open').textContent = monitorText('open');
}

// Only sample while the tester is visible. A late reply cannot repopulate a closed or signed-out view.
let testerGeneration = 0, testerTimer;
const triggerPeaks = new Map();
const padButtons = [[1,'Create'],[2,'L3'],[4,'R3'],[8,'Options'],[16,'↑'],[32,'→'],[64,'↓'],[128,'←'],
  [256,'L2'],[512,'R2'],[1024,'L1'],[2048,'R1'],[4096,'△'],[8192,'○'],[16384,'×'],[32768,'□'],[65536,'PS'],[1048576,'Touch']];
function padReading(pad) {
  const peaks = triggerPeaks.get(pad.nr) || [0, 0];
  const trigger = (label, value, i) => {
    peaks[i] = Math.max(peaks[i], value);
    return el('div', { class: 'trigger nums' }, el('strong', { text: label }),
      el('progress', { max: 255, value, 'aria-label': label }), el('span', { text: value + ' / 255' }),
      el('small', { text: monitorText('peak') + ' ' + peaks[i] }));
  };
  triggerPeaks.set(pad.nr, peaks);
  const stick = (label, x, y) => el('div', { class: 'stick nums' },
    svgEl('svg', { viewBox: '0 0 280 280', 'aria-hidden': 'true' },
      svgEl('circle', { cx: 140, cy: 140, r: 128, fill: 'none', stroke: 'currentColor', 'stroke-width': 4 }),
      svgEl('path', { d: 'M12 140H268 M140 12V268', stroke: 'currentColor', 'stroke-width': 2 }),
      svgEl('circle', { cx: x + 12, cy: y + 12, r: 12, fill: 'currentColor' })),
    el('span', { text: label + '  ' + x + ' / ' + y }));
  return el('article', { class: 'pad-reading' },
    el('strong', { text: monitorText('pad') + ' ' + (pad.nr + 1) + '  ·  ' + monitorText('last') + ' ' + Math.floor(pad.age_ms / 1000) + ' s' }),
    trigger('L2', pad.lt, 0), trigger('R2', pad.rt, 1),
    el('div', { class: 'row' }, stick('L', pad.lx, pad.ly), stick('R', pad.rx, pad.ry)),
    el('div', { class: 'pad-keys' }, ...padButtons.map(([mask, name]) =>
      el('span', { class: pad.buttons & mask ? 'pressed' : '', text: (pad.buttons & mask ? '✓ ' : '') + name }))));
}
function stopTester() {
  ++testerGeneration;
  clearTimeout(testerTimer);
  triggerPeaks.clear();
  document.getElementById('tester').hidden = true;
  document.getElementById('pad-readings').replaceChildren();
}
async function samplePads(generation) {
  if (generation !== testerGeneration || document.hidden) return;
  let delay = 150;
  try {
    const { pads } = await api('/api/padtest');
    if (generation !== testerGeneration) return;
    for (const nr of triggerPeaks.keys()) if (!pads.some(p => p.nr === nr)) triggerPeaks.delete(nr);
    if (!pads.length) delay = 700;
    $('pad-readings').replaceChildren(...(pads.length ? pads.map(padReading) : [monitorText('empty')]));
  } catch {
    if (generation !== testerGeneration) return;
    $('pad-readings').textContent = monitorText('failed');
    delay = 2000;
  }
  testerTimer = setTimeout(() => samplePads(generation), delay);
}
document.getElementById('haptic-clear').addEventListener('click', async () => {
  if (!confirm(monitorText('hapticAsk'))) return;
  try {
    await api('/api/haptics/clear', {});
    notice(monitorText('hapticCleared'));
    refreshAfterChange();
  } catch (e) { failed(e); }
});
document.getElementById('test-open').addEventListener('click', () => {
  stopTester();
  $('tester').hidden = false;
  $('tester-heading').textContent = monitorText('heading');
  $('tester-help').textContent = monitorText('help');
  $('tester-heading').focus();
  samplePads(testerGeneration);
});
document.getElementById('reset-peaks').addEventListener('click', () => {
  triggerPeaks.clear();
  clearTimeout(testerTimer);
  samplePads(++testerGeneration);
});
document.getElementById('test-close').addEventListener('click', () => { stopTester(); $('test-open').focus(); });
document.addEventListener('visibilitychange', () => { if (document.hidden) stopTester(); });

window.addEventListener('prospero:language', () => {
  if (currentTab !== 'overview' || $('app').hidden) return;
  if (lastOverview && !$('monitor-state').classList.contains('offline')) updateMonitor(lastOverview);
  $('tester-heading').textContent = monitorText('heading');
  $('tester-help').textContent = monitorText('help');
});
