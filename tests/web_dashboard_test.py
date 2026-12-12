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
const overview = {host:{name:'Test',version:'0.9.0',firmware:'13.00',port:47989},status:{},streams:[],devices:[],pairings:[]};
let samples = 0;
window.fetch = async path => {
  const pad = {nr:0,lt:255,rt:0,lx:128,ly:128,rx:123,ry:45,buttons:256,age_ms:18};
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
    $('test-open').click();
    await new Promise(resolve => setTimeout(resolve, 50));
    check(samples && document.querySelector('progress').value === 255, 'trigger');
    check(document.querySelector('.pad-keys .pressed').textContent.includes('L2'), 'buttons');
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
