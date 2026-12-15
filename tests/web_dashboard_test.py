# SPDX-License-Identifier: GPL-3.0-only
"""Run the embedded page in headless Chrome with only local fixture responses."""
import pathlib
import shutil
import subprocess
import tempfile

page = pathlib.Path(__file__).resolve().parents[1] / 'src/web/page'
chrome = shutil.which('google-chrome') or shutil.which('chromium')
if not chrome:
    raise SystemExit('Install Google Chrome or Chromium to run web_dashboard_test.py')

fixture = """
<script>
const overview = {host:{name:'Test',version:'1.0.0-rc.2-debug',firmware:'13.00',port:47989},status:{audio:{source_channels:12,requested_channels:6,rms:[0.015,0.023,...Array(10).fill(0)],haptics:{mode:'native',state:'waveform',packets:234,active_packets:50,blocks_sent:181,send_failures:0}}},streams:[],devices:[],pairings:[]};
const fetchBlob = window.fetch.bind(window);
let samples = 0, pull = 255;
let pinBody;
window.fetch = async (path, opts) => {
  if (path === '/api/pin') pinBody = JSON.parse(opts.body);
  const pad = {nr:0,lt:pull,rt:0,lx:128,ly:128,rx:123,ry:45,buttons:256,age_ms:18};
  if (path === '/api/padtest') samples++;
  const result = path === '/api/overview' ? overview : path === '/api/padtest' ? {pads:[pad]} : {};
  return new Response(JSON.stringify(result), {headers:{'Content-Type':'application/json'}});
};
window.addEventListener('load', async () => {
  const check = (ok, message) => { if (!ok) throw Error(message); };
  try {
    await refresh();
    for (const [language, label] of [['de','Übersicht'], ['zh-CN','概览'], ['en','Overview']]) {
      $('language').value = language;
      $('language').dispatchEvent(new Event('change', {bubbles:true}));
      check($('tabbutton-overview').textContent === label, 'language ' + language);
    }
    check(!$('app').hidden && !$('monitor-title').textContent.includes('…'), 'overview');
    check(!samples && $('stream-card').hidden, 'idle');
    check(!document.querySelector('.channel-level'), 'no idle meters');
    check(!$('setup-actions').hidden && $('pair-submit').disabled, 'first device setup');
    $('setup-pair').click();
    check(document.activeElement === $('pin'), 'pairing focus');
    const first = {id:'a'.repeat(32), name:'<b>Tablet</b>'}, second = {id:'b'.repeat(32), name:'Close'};
    overview.pairings = [first, second];
    await refresh();
    const target = $('pin-target');
    check(!target.hidden && !target.value && !target.querySelector('b'), 'choose a request');
    target.value = second.id;
    target.dispatchEvent(new Event('change'));
    $('pin').value = '12345';
    check(!$('pin').checkValidity(), 'reject long PIN');
    $('pin').value = '0123';
    overview.pairings.reverse();
    await refresh();
    check(target.value === second.id && $('pin').value === '0123', 'request follows ID');
    $('pin-form').requestSubmit();
    await new Promise(resolve => setTimeout(resolve, 50));
    check(pinBody.id === second.id && pinBody.pin === '0123', 'correct pairing target');
    overview.pairings = [first];
    await refresh();
    $('pin').value = '1234';
    overview.pairings = [second];
    await refresh();
    check(!$('pin').value && target.value === second.id, 'never reuse PIN for replacement');
    overview.pairings = [];
    await refresh();
    check($('pair-submit').disabled, 'no stale request');
    overview.history = [{name:'PrivateName',uuid:'PrivateID',mode:'1920x1080@60',codec:'HEVC',hdr:'0',
      ended:'12345',secs:'60',capture_losses:'3',peak_rtt_ms:'157',rtt_ms:'9',missing_frames:'0',recoveries:'2'},
      {name:'Older host',mode:'-',secs:'30',codec:'H.264',ended:'12344'}];
    await refresh();
    const [current, old] = $('history').children;
    check(current.textContent.includes('peak ping 157 ms') && current.textContent.includes('Capture stopped'), 'diagnosis');
    check(!old.textContent.includes('capture interruptions'), 'legacy data');
    current.querySelector('button.ghost').click();
    const report = () => $('trial-report').textContent;
    check($('trial').open && !report().includes('Private') && !report().includes('12345'), 'report privacy');
    check(report().includes('ProsperoSunshine 1.0.0-rc.2-debug / FW 13.00'), 'candidate version');
    check(report().includes('client_drops=?') && report().includes('capture_losses=3'), 'unknown drops');
    $('trial-path').value = 'tailnet';
    $('trial-tv').value = 'standby';
    $('trial-drops').value = '0';
    $('trial-drops').dispatchEvent(new Event('input',{bubbles:true}));
    check(report().includes('path=tailnet') && report().includes('tv=standby') && report().includes('client_drops=0'), 'trial');
    check($('trial').scrollWidth <= $('trial').clientWidth, 'report width');
    const originalClick = HTMLAnchorElement.prototype.click;
    let download;
    HTMLAnchorElement.prototype.click = function() { download = {name:this.download, url:this.href}; };
    $('trial-form').requestSubmit();
    HTMLAnchorElement.prototype.click = originalClick;
    check(download.name === 'stream-report.txt' && !document.getElementById('trial').open, 'report submit');
    const contents = await (await fetchBlob(download.url)).text();
    check(contents.trim() === report() && !contents.includes('Private'), 'report download');
    old.querySelector('button.ghost').click();
    check(report().includes('path=?') && report().includes('capture_losses=?') && report().includes('client_drops=?'), 'reset');
    $('trial-close').click();
    overview.status.capture_unstable = true;
    overview.foreground = {state:'title',name:'<b>Game</b>'};
    overview.streams.push({uuid:'-', name:'Phone',mode:'1920x1080@60',codec:'HEVC',pads:'1',secs:'15',
      sent_kbps:'12300',kbps:'20000',rtt_ms:'8',link:{step:2,rtt:[8,9],lost:[0,1]}});
    await refresh();
    for (const [language, label] of [['de','Übersicht'], ['zh-CN','概览'], ['en','Overview']]) {
      $('language').value = language;
      $('language').dispatchEvent(new Event('change', {bubbles:true}));
      check($('tabbutton-overview').textContent === label, 'language ' + language);
    }
    check(!$('capture-alert').hidden && !$('stream-card').hidden, 'capture loss');
    check($('monitor-title').textContent === '<b>Game</b>' && !$('monitor-title').children.length, 'text safety');
    check($('monitor-metrics').textContent.includes('12.3 Mbit/s') && document.querySelector('.spark'), 'live metrics');
    check(document.querySelectorAll('.channel-level meter').length === 12, 'source meters');
    check($('monitor-metrics').textContent.includes('0.0150') && $('monitor-metrics').textContent.includes('181'), 'audio and haptics');
    delete overview.status.audio;
    await refresh();
    check(!document.querySelector('.channel-level'), 'older host');
    $('test-open').click();
    await new Promise(resolve => setTimeout(resolve, 50));
    check(samples && document.querySelector('progress').value === 255, 'trigger');
    check(document.querySelector('.pad-keys .pressed').textContent.includes('L2'), 'buttons');
    pull = 96;
    $('reset-peaks').click();
    await new Promise(resolve => setTimeout(resolve, 50));
    check($('pad-readings').textContent.includes('Peak 96'), 'peak reset');
    check(document.documentElement.scrollWidth <= innerWidth, 'overflow ' + innerWidth);
    selectTab('players');
    check($('tester').hidden && !$('pad-readings').children.length, 'cleanup');
    const before = samples;
    await new Promise(resolve => setTimeout(resolve, 300));
    check(samples === before, 'background requests');
    document.body.dataset.result = 'passed';
  } catch (e) { document.body.dataset.result = 'failed ' + e.message; }
});
</script>
"""
with tempfile.TemporaryDirectory() as tmp:
    root = pathlib.Path(tmp)
    for asset in page.iterdir():
        shutil.copy(asset, root)
    html = (page / 'index.html').read_text().replace('src="/', 'src="').replace('href="/', 'href="')
    (root / 'index.html').write_text(html.replace('</head>', fixture + '</head>'))
    for width in (390, 1280):
        result = subprocess.run([chrome, '--headless', '--disable-gpu', '--no-first-run',
                                 '--disable-background-networking', '--user-data-dir=' + str(root / 'profile'),
                                 '--window-size=' + str(width) + ',900', '--virtual-time-budget=1500',
                                 '--dump-dom', (root / 'index.html').as_uri()],
                                capture_output=True, text=True, timeout=30, check=True)
        if 'data-result="passed"' not in result.stdout:
            raise SystemExit(next((line for line in result.stdout.splitlines() if '<body' in line), result.stderr))
        print('PASS dashboard', width)
