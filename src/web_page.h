#pragma once
#include <Arduino.h>

// Owner control panel, Lao + English. Served at http://<device-ip>/ (login: admin / adminPass).
// Works offline (setup hotspot has no internet): system fonts only, no external files.
static const char WEB_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="lo"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#23306B">
<title>CYD Pay</title>
<style>
:root{--ind:#23306B;--ind2:#3A4A8F;--mari:#F2A900;--jade:#0F7B5F;--jadebg:#E3F3EC;--red:#B42318;--redbg:#FCE9E7;
--amber:#B45309;--amberbg:#FEF3D7;--mist:#EDF0F5;--ink:#172033;--mut:#5B6478;--line:#D9DFE8;--white:#fff;
/* Latin fonts first (they have no Lao, so Lao falls through to the Lao fonts) */
--f:system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",Arial,"Noto Sans Lao UI","Noto Sans Lao","Lao Sangam MN","Phetsarath OT","Saysettha OT",sans-serif}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%}
body{margin:0;font:16px/1.55 var(--f);background:var(--mist);color:var(--ink);padding-bottom:calc(76px + env(safe-area-inset-bottom))}
button,input,select,textarea{font:inherit;color:inherit}
:focus-visible{outline:3px solid var(--mari);outline-offset:2px}
.num{font-variant-numeric:tabular-nums}
/* header + woven hem */
header{background:var(--ind);color:#fff;padding:12px 16px 0;padding-top:calc(12px + env(safe-area-inset-top))}
.bar{display:flex;align-items:center;gap:10px;max-width:640px;margin:auto}
.bar h1{font-size:18px;font-weight:600;margin:0;flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.lang{display:flex;border:1px solid #ffffff55;border-radius:10px;overflow:hidden}
.lang button{background:none;border:0;color:#fff;padding:6px 11px;font-size:14px;cursor:pointer}
.lang button[aria-pressed=true]{background:#fff;color:var(--ind);font-weight:600}
.hero{max-width:640px;margin:auto;padding:18px 0 22px}
.hero p{margin:0;color:#C9D0EA;font-size:15px}
.hero .total{font-size:clamp(44px,13vw,64px);font-weight:700;line-height:1.1;letter-spacing:-.5px;margin:4px 0 2px}
.hero .total small{font-size:.42em;font-weight:600;margin-left:8px;color:var(--mari)}
.hem{height:10px;margin:0 -16px;background:
 linear-gradient(135deg,var(--ind) 25%,transparent 25%) -5px 0/10px 10px,
 linear-gradient(225deg,var(--ind) 25%,transparent 25%) -5px 0/10px 10px,
 linear-gradient(315deg,var(--ind) 25%,transparent 25%) 0 0/10px 10px,
 linear-gradient(45deg,var(--ind) 25%,transparent 25%) 0 0/10px 10px,var(--mari)}
header.slim .hero{display:none}
header.slim .bar{padding-bottom:12px}
main{max-width:640px;margin:auto;padding:18px 16px 8px}
section[data-tab]{display:none}section[data-tab].on{display:block}
h2{font-size:19px;margin:28px 0 10px;font-weight:700}
h2:first-child{margin-top:4px}
h3{font-size:16px;margin:20px 0 6px;font-weight:600}
p.lead{margin:0 0 14px;color:var(--mut)}
.panel{background:var(--white);border:1px solid var(--line);border-radius:14px;padding:16px}
.panel+.panel{margin-top:12px}
label{display:block;font-size:15px;color:var(--mut);margin:14px 0 6px}
label:first-child{margin-top:0}
input,select,textarea{width:100%;padding:12px;border:1.5px solid var(--line);border-radius:12px;background:#fff;font-size:17px}
input:focus,select:focus,textarea:focus{border-color:var(--ind2);outline:none;box-shadow:0 0 0 3px #3A4A8F33}
input[type=range]{accent-color:var(--ind)}
textarea{font:13px/1.5 ui-monospace,Menlo,Consolas,monospace;min-height:90px}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:8px;min-height:50px;padding:10px 18px;border-radius:14px;border:1.5px solid var(--ind);background:#fff;color:var(--ind);font-weight:600;cursor:pointer;font-size:16px;text-decoration:none}
.btn.main{background:var(--mari);border-color:var(--mari);color:var(--ind);font-size:18px;min-height:56px}
.btn.solid{background:var(--ind);color:#fff}
.btn.danger{border-color:var(--redbg);background:var(--redbg);color:var(--red)}
.btn.small{min-height:40px;padding:6px 12px;font-size:15px;border-radius:10px}
.btn.wide{width:100%}
.btn:disabled{opacity:.5}
.row{display:flex;gap:10px;flex-wrap:wrap}.row>*{flex:1}
.mt{margin-top:14px}
.hint{font-size:14px;color:var(--mut);margin:6px 0 0}
.toggle{display:flex;align-items:center;gap:12px;padding:12px 0;margin:0;border-top:1px solid var(--line);cursor:pointer;color:var(--ink);font-size:16px}
.toggle:first-child{border-top:0;padding-top:0}
.toggle span{flex:1}
.toggle input{width:24px;height:24px;accent-color:var(--ind)}
/* home */
.notice{display:flex;gap:12px;align-items:flex-start;background:var(--amberbg);color:#5A3A04;border-radius:14px;padding:14px 16px;margin-bottom:16px}
.notice b{display:block}
.health{display:grid;grid-template-columns:1fr 1fr;gap:1px;background:var(--line);border:1px solid var(--line);border-radius:14px;overflow:hidden}
.health button{background:#fff;border:0;text-align:left;padding:12px 14px;cursor:pointer}
.health .k{font-size:13px;color:var(--mut);display:block}
.health .v{font-size:15px;font-weight:600;display:flex;align-items:baseline;gap:7px}
.health .v .dot{transform:translateY(-1px)}
.dot{width:10px;height:10px;border-radius:50%;background:var(--mut);flex:none}
.dot.ok{background:var(--jade)}.dot.warn{background:var(--mari)}.dot.bad{background:var(--red)}
.sale{border-radius:14px;padding:18px;background:#fff;border:1px solid var(--line)}
.sale .s{font-weight:600}
.sale .amt{font-size:36px;font-weight:700;line-height:1.2;margin:2px 0}
.sale.pending{border-color:var(--ind2);box-shadow:inset 4px 0 0 var(--ind2)}
.sale.paid{background:var(--jadebg);border-color:var(--jadebg);color:#0A5A45}
.sale.bad{background:var(--redbg);border-color:var(--redbg);color:var(--red)}
.sale.idle{color:var(--mut)}
.amount{font-size:34px;font-weight:700;text-align:right;padding:10px 14px}
.list{list-style:none;margin:0;padding:0;background:#fff;border:1px solid var(--line);border-radius:14px}
.list li{display:flex;justify-content:space-between;gap:12px;padding:11px 14px;border-top:1px solid var(--line)}
.list li:first-child{border-top:0}
.list .m{font-size:13px;color:var(--mut)}
.list .a{font-weight:700;white-space:nowrap}
.list .a.paid{color:var(--jade)}.list .a.other{color:var(--mut);font-weight:500;text-decoration:line-through}
.head{display:flex;justify-content:space-between;align-items:baseline;gap:10px}
.head a{font-size:15px;color:var(--ind2)}
/* steps */
.step{position:relative;padding-left:44px;margin-top:24px}
.step:first-of-type{margin-top:6px}
.step>.n{position:absolute;left:0;top:0;width:32px;height:32px;border-radius:50%;background:#fff;border:2px solid var(--ind);color:var(--ind);font-weight:700;display:grid;place-items:center}
.step.done>.n{background:var(--jade);border-color:var(--jade);color:#fff}
.step>h3{margin:3px 0 10px;font-size:17px}
details.help{background:#fff;border:1px solid var(--line);border-radius:14px;margin-top:12px}
details.help summary{padding:14px 16px;font-weight:600;cursor:pointer;color:var(--ind)}
details.help ol,details.help ul{margin:0;padding:0 16px 16px 36px}
details.help li{margin:6px 0}
.nets{display:flex;flex-direction:column;gap:6px;margin-top:10px}
.nets button{display:flex;justify-content:space-between;align-items:center;background:#fff;border:1.5px solid var(--line);border-radius:12px;padding:10px 14px;cursor:pointer;text-align:left}
.nets button[aria-pressed=true]{border-color:var(--ind);background:#F0F2FA}
.sig{font-size:13px;color:var(--mut)}
/* gateways */
.gws{display:flex;flex-direction:column;gap:8px}
.gw{display:flex;gap:12px;align-items:center;margin:0;color:var(--ink);font-size:16px;background:#fff;border:1.5px solid var(--line);border-radius:14px;padding:13px 14px;cursor:pointer}
.gw input{width:22px;height:22px;accent-color:var(--ind);flex:none}
.gw b{font-weight:600;display:block}
.gw .src{font-size:13px;color:var(--mut)}
.gw:has(input:checked){border-color:var(--ind);background:#F0F2FA}
.result{border-radius:12px;padding:12px 14px;margin-top:12px}
.result.ok{background:var(--jadebg);color:#0A5A45}.result.bad{background:var(--redbg);color:var(--red)}.result.wait{background:#F0F2FA;color:var(--ind)}
pre{background:#1B2240;color:#E6E9F5;padding:12px;border-radius:12px;font-size:12.5px;white-space:pre-wrap;word-break:break-all;max-height:320px;overflow:auto;margin:8px 0 0}
code{font:13px ui-monospace,Menlo,Consolas,monospace;background:#E6EAF2;padding:1px 5px;border-radius:5px;word-break:break-all}
ol.howto{margin:0;padding-left:22px}ol.howto li{margin:6px 0}
.chips{display:flex;gap:8px;flex-wrap:wrap;margin:12px 0 4px}
table.ref{width:100%;border-collapse:collapse;font-size:14px}
table.ref td{padding:7px 4px;border-top:1px solid var(--line);vertical-align:top}
table.ref td:first-child{white-space:nowrap;padding-right:10px}
.ep{border-top:1px solid var(--line);padding:12px 0}.ep:first-child{border-top:0;padding-top:0}
.ep .verb{font:600 12px ui-monospace,Menlo,Consolas,monospace;background:var(--ind);color:#fff;border-radius:6px;padding:2px 6px;margin-right:6px}
.keybox{display:flex;gap:8px;align-items:center}
.keybox code{flex:1;font-size:15px;padding:10px;background:#F0F2FA}
/* nav */
nav{position:fixed;left:0;right:0;bottom:0;background:#fff;border-top:1px solid var(--line);display:flex;justify-content:center;padding-bottom:env(safe-area-inset-bottom);z-index:5}
nav .in{display:flex;max-width:640px;width:100%}
nav button{flex:1;background:none;border:0;padding:8px 2px 9px;display:flex;flex-direction:column;align-items:center;gap:2px;font-size:12.5px;color:var(--mut);cursor:pointer;position:relative;min-height:62px}
nav svg{width:24px;height:24px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
nav button[aria-current=page]{color:var(--ind);font-weight:600}
nav button[aria-current=page]::before{content:"";position:absolute;top:0;left:22%;right:22%;height:3px;border-radius:0 0 3px 3px;background:var(--mari)}
.toast{position:fixed;left:50%;bottom:calc(86px + env(safe-area-inset-bottom));transform:translateX(-50%);background:var(--ink);color:#fff;padding:12px 18px;border-radius:12px;display:none;z-index:9;max-width:90%;text-align:center}
@media (prefers-reduced-motion:no-preference){.toast.show{animation:up .2s ease-out}@keyframes up{from{opacity:0;transform:translate(-50%,8px)}}}
.hide{display:none!important}
</style></head><body>

<header id="hdr">
 <div class="bar"><h1 id="shop">CYD Pay</h1>
  <div class="lang" role="group" aria-label="Language"><button data-l="lo">ລາວ</button><button data-l="en">EN</button></div></div>
 <div class="hero"><p data-t="today"></p>
  <div class="total num"><span id="today">–</span><small id="cur">ກີບ</small></div>
  <p id="cnt"></p></div>
 <div class="hem"></div>
</header>

<main>
<!-- ======================= HOME ======================= -->
<section data-tab="home" class="on">
 <div class="notice hide" id="noWifi"><div><b data-t="noWifi"></b>
  <button class="btn small solid mt" onclick="go('setup')" data-t="fixWifi"></button></div></div>
 <div class="notice hide" id="notReady"><div><b data-t="notReady"></b>
  <button class="btn small solid mt" onclick="go('pay')" data-t="goSetup"></button></div></div>

 <div class="health" id="health">
  <button onclick="go('setup')"><span class="k">WiFi</span><span class="v"><i class="dot" id="hWifiD"></i><span id="hWifi"></span></span></button>
  <button onclick="go('pay')"><span class="k" data-t="hGw"></span><span class="v"><i class="dot" id="hGwD"></i><span id="hGw"></span></span></button>
  <button onclick="go('pay')"><span class="k" data-t="hPush"></span><span class="v"><i class="dot" id="hPushD"></i><span id="hPush"></span></span></button>
  <button onclick="go('device')"><span class="k" data-t="hSd"></span><span class="v"><i class="dot" id="hSdD"></i><span id="hSd"></span></span></button>
 </div>

 <h2 data-t="now"></h2>
 <div class="sale idle" id="sale"></div>
 <div class="row mt hide" id="saleBtns">
  <button class="btn danger" onclick="post('/api/cancel')" data-t="cancel"></button>
  <button class="btn solid" id="confirmBtn" onclick="confirmPaid()" data-t="confirm"></button>
 </div>

 <h2 data-t="take"></h2>
 <div class="panel">
  <label for="amount" data-t="amount"></label>
  <input id="amount" class="amount num" inputmode="numeric" placeholder="0" autocomplete="off">
  <button class="btn main wide mt" onclick="newSale()" data-t="showQr"></button>
 </div>

 <div class="head"><h2 data-t="recent"></h2><a href="/transactions.csv" data-t="csv"></a></div>
 <ul class="list" id="hist"></ul>
</section>

<!-- ======================= SETUP ======================= -->
<section data-tab="setup">
 <h2 data-t="setupT"></h2>
 <p class="lead" data-t="setupLead"></p>

 <div class="step" id="st1"><span class="n">1</span><h3 data-t="s1"></h3>
  <div class="panel">
   <p class="hint" id="wifiNow" style="margin:0 0 10px"></p>
   <button class="btn small" onclick="scan()" data-t="scan"></button>
   <div class="nets" id="nets"></div>
   <label for="wifiSsid" data-t="wifiName"></label><input id="wifiSsid" autocomplete="off">
   <label for="wifiPass" data-t="wifiPass"></label><input id="wifiPass" type="password" autocomplete="new-password">
   <button class="btn solid wide mt" onclick="save()" data-t="saveWifi"></button>
  </div>
  <details class="help" id="wifiHelp"><summary data-t="wifiHelpT"></summary><ol data-t="wifiHelp" data-html></ol></details>
 </div>

 <div class="step" id="st2"><span class="n">2</span><h3 data-t="s2"></h3>
  <div class="panel">
   <label for="shopName" data-t="shopName"></label><input id="shopName">
   <label for="currency" data-t="currency"></label>
   <select id="currency"><option value="LAK">ກີບ (LAK)</option><option value="THB">ບາດ (THB)</option></select>
   <button class="btn solid wide mt" onclick="save()" data-t="save"></button>
  </div>
 </div>

 <div class="step" id="st3"><span class="n">3</span><h3 data-t="s3"></h3>
  <div class="panel"><p class="hint" style="margin:0 0 12px" id="s3now"></p>
   <button class="btn solid wide" onclick="go('pay')" data-t="goPay"></button></div>
 </div>

 <div class="step" id="st4"><span class="n">4</span><h3 data-t="s4"></h3>
  <div class="panel">
   <label class="toggle"><span data-t="sound"></span><input type="checkbox" id="sound"></label>
   <label class="toggle"><span data-t="voice"></span><input type="checkbox" id="voice"></label>
   <label for="voicePack" data-t="pack"></label>
   <select id="voicePack"><option value="my" data-t="packMy"></option><option value="ai" data-t="packAi"></option></select>
   <label for="volume"><span data-t="volume"></span> <b id="volv" class="num"></b></label>
   <input type="range" id="volume" min="0" max="100" step="10" oninput="$('volv').textContent=this.value" style="padding:0;border:0">
   <p class="hint" id="voiceInfo"></p>
   <div class="row mt"><button class="btn" onclick="testVoice()" data-t="testVoice"></button>
    <button class="btn solid" onclick="save()" data-t="save"></button></div>
  </div>
 </div>
</section>

<!-- ======================= PAYMENTS ======================= -->
<section data-tab="pay">
 <h2 data-t="payT"></h2>
 <p class="lead" data-t="payLead"></p>
 <div class="gws" id="gws" role="radiogroup"></div>
 <input type="hidden" id="gateway">

 <div class="panel mt" id="gwHttp">
  <label for="gatewayKey" id="keyLabel">Secret key</label><input id="gatewayKey" type="password" autocomplete="off">
  <div id="extraBox"><label for="gatewayExtra" id="extraLabel"></label><input id="gatewayExtra"></div>
 </div>
 <div class="panel mt hide" id="gwStatic">
  <label data-t="staticT"></label>
  <label class="btn small" style="display:inline-flex;margin:0"><span data-t="pickImg"></span><input type="file" accept="image/*" onchange="readQrImage(this)" class="hide"></label>
  <textarea id="qrTemplate" class="mt" placeholder="000201010211..."></textarea>
  <p class="hint" id="qrInfo"></p>
  <p class="hint" data-t="staticHint"></p>
 </div>

 <div class="panel mt">
  <label for="qrTimeoutSec" data-t="timeout"></label><input id="qrTimeoutSec" class="num" type="number" min="30" max="1800" inputmode="numeric">
  <label class="toggle mt"><span data-t="manual"></span><input type="checkbox" id="allowManualConfirm"></label>
 </div>
 <div class="row mt"><button class="btn" onclick="testGw()" data-t="test"></button><button class="btn solid" onclick="save()" data-t="save"></button></div>
 <div id="gwTest"></div>

 <h2 data-t="addT"></h2>
 <p class="lead" data-t="addLead"></p>
 <div class="panel">
  <ol class="howto" data-t="addSteps" data-html></ol>
  <div class="chips">
   <button class="btn small" onclick="tpl('own')" data-t="tplOwn"></button>
   <button class="btn small" onclick="tpl('stripe')">Stripe</button>
   <button class="btn small" onclick="tpl('static')" data-t="tplStatic"></button>
  </div>
  <div class="row"><select id="profSel" aria-label="profile"></select><button class="btn small" style="flex:0" onclick="loadProf()" data-t="open"></button></div>
  <textarea id="profJson" style="min-height:260px;margin-top:10px" spellcheck="false" placeholder='{"id":"my-gateway", ...}'></textarea>
  <div class="row mt"><button class="btn solid" onclick="saveProf()" data-t="saveGw"></button><button class="btn danger" onclick="delProf()" data-t="delGw"></button></div>
  <details class="help"><summary data-t="refT"></summary>
   <div style="padding:0 16px 14px"><table class="ref"><tbody id="refBody"></tbody></table></div></details>
 </div>
</section>

<!-- ======================= CONNECT (POS / apps) ======================= -->
<section data-tab="connect">
 <h2 data-t="conT"></h2>
 <p class="lead" data-t="conLead"></p>
 <div class="panel">
  <label data-t="addr"></label>
  <p style="margin:0"><code id="addr1"></code><br><code>http://cydpay.local</code></p>
  <label class="mt">API key</label>
  <div class="keybox"><code id="apiKey">••••••••</code>
   <button class="btn small" onclick="showKey()" id="keyShow" data-t="showK"></button>
   <button class="btn small" onclick="copy(cfg.apiToken)" data-t="copy"></button></div>
  <p class="hint" data-t="keyHint"></p>
  <button class="btn small danger mt" onclick="newKey()" data-t="newKey"></button>
 </div>

 <h2 data-t="cmdT"></h2>
 <div class="panel" id="eps"></div>

 <h2 data-t="notifyT"></h2>
 <div class="panel">
  <p class="hint" style="margin:0 0 10px" data-t="notifyHint"></p>
  <label for="notifyUrl">URL</label><input id="notifyUrl" placeholder="http://192.168.1.20:8080/cydpay" inputmode="url">
  <button class="btn solid wide mt" onclick="save()" data-t="save"></button>
  <p class="hint mt" data-t="example"></p>
  <pre>{"event":"sale","status":"paid","ref":"000123","order":"POS-1001",
 "amount":70000,"currency":"LAK","method":"push","late":false,
 "gateway":"phajay","gatewayId":"HTOTF8WDSNFN","error":"","time":"2026-12-05 10:27"}</pre>
 </div>
</section>

<!-- ======================= DEVICE ======================= -->
<section data-tab="device">
 <h2 data-t="devT"></h2>
 <div class="panel"><p style="margin:0" id="devInfo" class="num"></p></div>

 <h3 data-t="calib"></h3>
 <div class="panel"><p class="hint" style="margin:0 0 10px" data-t="calibHint"></p>
  <button class="btn wide" onclick="post('/api/calibrate').then(()=>toast(t('calibGo')))" data-t="calibBtn"></button></div>

 <h3 data-t="passT"></h3>
 <div class="panel"><label for="adminPass" data-t="newPass"></label><input id="adminPass" type="password" autocomplete="new-password">
  <button class="btn solid wide mt" onclick="save()" data-t="save"></button></div>

 <h3 data-t="fwT"></h3>
 <div class="panel"><p class="hint" style="margin:0 0 10px" data-t="fwHint"></p>
  <input type="file" id="fw" accept=".bin"><button class="btn wide mt" onclick="ota()" data-t="fwBtn"></button></div>

 <h3 data-t="sdT"></h3>
 <div class="panel"><p class="hint" style="margin:0 0 10px" id="sdInfo"></p>
  <button class="btn danger wide" onclick="formatSd()" data-t="formatBtn"></button></div>

 <h3 data-t="restartT"></h3>
 <div class="panel"><button class="btn wide" onclick="if(confirm(t('restartAsk')))post('/api/restart')" data-t="restartBtn"></button></div>
</section>
</main>

<nav><div class="in">
 <button data-go="home"><svg viewBox="0 0 24 24"><path d="M3 11l9-7 9 7v9a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"/></svg><span data-t="tHome"></span></button>
 <button data-go="setup"><svg viewBox="0 0 24 24"><path d="M5 12.5a10 10 0 0 1 14 0M8.5 16a5 5 0 0 1 7 0M2 9a15 15 0 0 1 20 0"/><circle cx="12" cy="19.5" r="1"/></svg><span data-t="tSetup"></span></button>
 <button data-go="pay"><svg viewBox="0 0 24 24"><rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/><path d="M14 14h3v3h-3zM20 14v.01M14 20h.01M17 17h3v3"/></svg><span data-t="tPay"></span></button>
 <button data-go="connect"><svg viewBox="0 0 24 24"><path d="M9 7H6a4 4 0 0 0 0 8h3M15 7h3a4 4 0 0 1 0 8h-3M8 11h8"/></svg><span data-t="tCon"></span></button>
 <button data-go="device"><svg viewBox="0 0 24 24"><rect x="3" y="5" width="18" height="12" rx="2"/><path d="M8 21h8M12 17v4"/></svg><span data-t="tDev"></span></button>
</div></nav>
<div class="toast" id="toast" role="status"></div>

<script>
const T={
tHome:["ໜ້າຫຼັກ","Home"],tSetup:["ຕັ້ງຄ່າ","Setup"],tPay:["ຮັບເງິນ","Payments"],tCon:["ເຊື່ອມລະບົບ","Connect"],tDev:["ເຄື່ອງ","Device"],
today:["ຍອດຂາຍມື້ນີ້","Today's sales"],sales:["ລາຍການ","sales"],
notReady:["ຍັງຮັບເງິນບໍ່ໄດ້: ຕ້ອງຕັ້ງຊ່ອງທາງຮັບເງິນກ່ອນ","Not ready to take payments: set up a payment gateway first"],goSetup:["ຕັ້ງຄ່າດຽວນີ້","Set it up now"],
noWifi:["ເຄື່ອງຍັງບໍ່ໄດ້ເຊື່ອມ WiFi ຮ້ານ: ສ້າງ QR ຜ່ານ gateway ບໍ່ໄດ້","The device isn't on the shop WiFi: it can't create gateway QRs"],fixWifi:["ແກ້ WiFi","Fix WiFi"],
hGw:["ຊ່ອງທາງຮັບເງິນ","Payment gateway"],hPush:["ແຈ້ງເງິນເຂົ້າທັນທີ","Instant payment alerts"],hSd:["ບັດ SD","SD card"],
online:["ເຊື່ອມແລ້ວ","Connected"],hotspot:["ບໍ່ໄດ້ເຊື່ອມ","Not connected"],connecting:["ກຳລັງເຊື່ອມ...","Connecting..."],
ready:["ພ້ອມ","Ready"],notSet:["ຍັງບໍ່ຕັ້ງ","Not set up"],on:["ເປີດຢູ່","On"],off:["ບໍ່ມີ","Off"],okSd:["ໃຊ້ໄດ້","OK"],badSd:["ອ່ານບໍ່ໄດ້","Not readable"],
now:["ລາຍການປັດຈຸບັນ","Current sale"],idle:["ບໍ່ມີລາຍການລໍຖ້າຈ່າຍ","No sale waiting for payment"],
creating:["ກຳລັງສ້າງ QR...","Creating the QR..."],pending:["ລໍຖ້າລູກຄ້າສະແກນ","Waiting for the customer to scan"],checking:["ກຳລັງກວດສອບ...","Checking..."],
paid:["ໄດ້ຮັບເງິນແລ້ວ","Paid"],cancelled:["ຍົກເລີກແລ້ວ","Cancelled"],expired:["ໝົດເວລາ","Expired"],failed:["ບໍ່ສຳເລັດ","Failed"],
left:["ເຫຼືອ","left"],late:["ຈ່າຍຊ້າ","paid late"],cancel:["ຍົກເລີກ","Cancel"],confirm:["ໄດ້ຮັບເງິນແລ້ວ","Mark as paid"],
confirmAsk:["ກວດໃນແອັບທະນາຄານແລ້ວບໍ່ ວ່າເງິນເຂົ້າແທ້?","Did you check in your bank app that the money arrived?"],
take:["ຮັບເງິນຈາກໂທລະສັບນີ້","Take a payment from this phone"],amount:["ຈຳນວນເງິນ","Amount"],showQr:["ສະແດງ QR ເທິງເຄື່ອງ","Show QR on the device"],
needAmt:["ໃສ່ຈຳນວນເງິນກ່ອນ","Enter an amount first"],shown:["QR ຂຶ້ນເທິງເຄື່ອງແລ້ວ","The QR is on the device screen"],
recent:["ລາຍການລ່າສຸດ","Recent sales"],csv:["ດາວໂຫລດ CSV","Download CSV"],none:["ຍັງບໍ່ມີລາຍການ","No sales yet"],
setupT:["ຕັ້ງຄ່າເຄື່ອງ","Set up the device"],setupLead:["ເຮັດຕາມ 4 ຂັ້ນຕອນນີ້ຄັ້ງດຽວ. ຂັ້ນຕອນທີ່ສຳເລັດແລ້ວຈະເປັນສີຂຽວ.","Do these 4 steps once. Finished steps turn green."],
s1:["WiFi ຂອງຮ້ານ","Shop WiFi"],scan:["ຊອກຫາ WiFi","Find WiFi networks"],scanning:["ກຳລັງຊອກຫາ WiFi...","Searching for WiFi..."],noNets:["ບໍ່ພົບ WiFi. ລອງໃໝ່ອີກຄັ້ງ","No WiFi found. Try again"],
wifiName:["ຊື່ WiFi","WiFi name"],wifiPass:["ລະຫັດ WiFi","WiFi password"],unchanged:["(ບໍ່ປ່ຽນ)","(unchanged)"],saveWifi:["ບັນທຶກ ແລະ ເຊື່ອມຕໍ່","Save and connect"],
wifiOn:["ເຊື່ອມກັບ <b>{s}</b> ແລ້ວ · ສັນຍານ {r}","Connected to <b>{s}</b> · signal {r}"],
wifiOff:["ຕອນນີ້ບໍ່ໄດ້ເຊື່ອມ WiFi ຮ້ານ. ເຄື່ອງເປີດ WiFi ຂອງມັນເອງຊື່ <b>{a}</b>","Not connected to the shop WiFi. The device runs its own WiFi named <b>{a}</b>"],
sigGood:["ດີ","good"],sigOk:["ພໍໃຊ້","fair"],sigBad:["ອ່ອນ","weak"],
wifiHelpT:["ເຊື່ອມ WiFi ຮ້ານບໍ່ໄດ້? ເຮັດແນວນີ້","Can't connect to the shop WiFi? Do this"],
wifiHelp:["<li>ຖ້າເຊື່ອມບໍ່ໄດ້ພາຍໃນ 20 ວິນາທີ ເຄື່ອງຈະເປີດ WiFi ຂອງມັນເອງຊື່ <b>{a}</b> ລະຫັດ <b>12345678</b>. ໜ້າຈໍເຄື່ອງຈະມີ QR ໃຫ້ສະແກນ.</li><li>ໃຫ້ໂທລະສັບເຊື່ອມ WiFi ນັ້ນ ແລ້ວເປີດ <b>http://192.168.4.1</b> (ຊື່ຜູ້ໃຊ້ admin).</li><li>ກົດ “ຊອກຫາ WiFi”, ເລືອກ WiFi ຮ້ານ, ໃສ່ລະຫັດໃຫ້ຖືກ (ຕົວພິມໃຫຍ່-ນ້ອຍຕ່າງກັນ) ແລ້ວບັນທຶກ.</li><li>ເຄື່ອງໃຊ້ໄດ້ແຕ່ WiFi <b>2.4 GHz</b>. ຖ້າເຣົາເຕີມີສອງຊື່ (2.4G ແລະ 5G) ໃຫ້ເລືອກອັນ 2.4G.</li><li>ວາງເຄື່ອງໃຫ້ໃກ້ເຣົາເຕີ. ຖ້າສັນຍານ “ອ່ອນ” ເຄື່ອງອາດຫຼຸດເລື້ອຍໆ.</li><li>ເຄື່ອງຈະລອງເຊື່ອມ WiFi ຮ້ານຄືນເອງທຸກ 2 ນາທີ ເມື່ອບໍ່ມີໃຜໃຊ້ WiFi ຂອງເຄື່ອງ.</li>",
"<li>If it can't connect within 20 seconds, the device turns on its own WiFi named <b>{a}</b>, password <b>12345678</b>. The device screen shows a QR to scan.</li><li>Join that WiFi with your phone and open <b>http://192.168.4.1</b> (user admin).</li><li>Tap “Find WiFi networks”, pick the shop WiFi, type the password exactly (capital letters matter) and save.</li><li>The device only works with <b>2.4 GHz</b> WiFi. If your router shows two names (2.4G and 5G), pick the 2.4G one.</li><li>Keep the device close to the router. With a “weak” signal it may drop often.</li><li>The device retries the shop WiFi by itself every 2 minutes while nobody is using its own WiFi.</li>"],
s2:["ຮ້ານ","Shop"],shopName:["ຊື່ຮ້ານ","Shop name"],currency:["ສະກຸນເງິນ","Currency"],
s3:["ຊ່ອງທາງຮັບເງິນ","Payment gateway"],goPay:["ເລືອກຊ່ອງທາງຮັບເງິນ","Choose a payment gateway"],
s3ok:["ໃຊ້ <b>{g}</b> ຢູ່","Using <b>{g}</b>"],s3no:["ຍັງບໍ່ໄດ້ຕັ້ງ","Not set up yet"],
s4:["ສຽງ","Sound"],sound:["ເປີດສຽງ","Sound on"],voice:["ເວົ້າຈຳນວນເງິນເມື່ອໄດ້ຮັບເງິນ","Say the amount when paid"],pack:["ຊຸດສຽງ","Voice"],
packMy:["ສຽງຂອງຮ້ານ (ອັດເອງ)","Shop's own recording"],packAi:["ສຽງ AI","AI voice"],volume:["ຄວາມດັງ","Volume"],testVoice:["ລອງຟັງ 70,000 ກີບ","Play 70,000 kip"],
voiceOk:["ພົບໄຟລ໌ສຽງໃນບັດ SD","Voice files found on the SD card"],voiceNo:["ບໍ່ພົບໄຟລ໌ສຽງໃນບັດ SD: ຈະມີແຕ່ສຽງຕິ໊ງ","No voice files on the SD card: only a beep will play"],
speaking:["ກຳລັງເວົ້າ 70,000 ກີບ","Saying 70,000 kip"],
save:["ບັນທຶກ","Save"],saved:["ບັນທຶກແລ້ວ","Saved"],
savedWifi:["ບັນທຶກແລ້ວ. ເຄື່ອງກຳລັງເຊື່ອມ WiFi ໃໝ່ (ປະມານ 20 ວິນາທີ). ຖ້າໜ້ານີ້ຫາຍໄປ ໃຫ້ໂທລະສັບເຊື່ອມ WiFi ຮ້ານ ແລ້ວເປີດ http://cydpay.local","Saved. The device is joining the new WiFi (about 20 seconds). If this page stops working, join the shop WiFi and open http://cydpay.local"],
payT:["ຮັບເງິນຜ່ານໃສ","How you get paid"],payLead:["ເລືອກໜຶ່ງອັນ, ໃສ່ key ຈາກ gateway, ກົດບັນທຶກ ແລ້ວກົດທົດສອບ.","Pick one, enter the key from the gateway, save, then test."],
builtin:["ມີໃນເຄື່ອງ","Built in"],fromSd:["ຈາກບັດ SD","From SD card"],
keyIsSet:["ຕັ້ງໄວ້ແລ້ວ: ປ່ອຍຫວ່າງຖ້າບໍ່ປ່ຽນ","Already set: leave empty to keep it"],keyPaste:["ວາງ key ທີ່ນີ້","Paste the key here"],
staticT:["QR ຮັບເງິນຂອງຮ້ານ (ແບບບໍ່ມີຈຳນວນເງິນ)","The shop's payment QR (without an amount)"],pickImg:["ເລືອກຮູບ QR","Choose a QR photo"],
staticHint:["ເຄື່ອງຈະໃສ່ຈຳນວນເງິນໃຫ້ເອງ. ແບບນີ້ເຄື່ອງບໍ່ຮູ້ວ່າເງິນເຂົ້າ: ຫຼັງກວດແອັບທະນາຄານແລ້ວ ໃຫ້ກົດຄ້າງປຸ່ມ “ໄດ້ຮັບ” ເທິງເຄື່ອງ.","The device adds the amount for you. With this option it can't see payments: after checking your bank app, hold the “paid” button on the device."],
qrOk:["ອ່ານ QR ໄດ້","QR read"],qrShop:["ຮ້ານ","shop"],qrBad:["ບໍ່ແມ່ນ QR ຮັບເງິນ (ຕ້ອງຂຶ້ນຕົ້ນດ້ວຍ 000201)","Not a payment QR (it must start with 000201)"],
reading:["ກຳລັງອ່ານ QR...","Reading the QR..."],readOk:["ອ່ານ QR ໄດ້ແລ້ວ: ກົດບັນທຶກ","QR read: now press Save"],readBad:["ອ່ານບໍ່ໄດ້: ລອງຮູບທີ່ຊັດກວ່າ","Couldn't read it: try a sharper photo"],
timeout:["ເວລາໃຫ້ລູກຄ້າຈ່າຍ (ວິນາທີ)","Time for the customer to pay (seconds)"],manual:["ອະນຸຍາດກົດຄ້າງ “ໄດ້ຮັບ” ເທິງເຄື່ອງ","Allow “hold = paid” on the device"],
test:["ທົດສອບການເຊື່ອມຕໍ່","Test connection"],testing:["ກຳລັງທົດສອບ: ສ້າງ QR 1,000...","Testing: creating a 1,000 QR..."],
testOk:["ເຊື່ອມຕໍ່ໄດ້. ສ້າງ QR ທົດສອບສຳເລັດ.","Connected. Test QR created."],testBad:["ເຊື່ອມຕໍ່ບໍ່ໄດ້","Connection failed"],
w401:["Key ບໍ່ຖືກ ຫຼື ໃຊ້ key ທົດລອງກັບແບບໃຊ້ງານຈິງ.","Wrong key, or a test key used with the live profile."],
w403:["ເຊີບເວີຂອງ gateway ປະຕິເສດ. ບັນຫາຢູ່ຝັ່ງ gateway: ລອງໃໝ່ພາຍຫຼັງ ຫຼື ຕິດຕໍ່ເຂົາ.","The gateway's server refused. The problem is on their side: try later or contact them."],
wNet:["ເຄື່ອງບໍ່ມີອິນເຕີເນັດ: ກວດ WiFi ກ່ອນ.","The device has no internet: check the WiFi first."],
wStatic:["ແບບ QR ຂອງຮ້ານບໍ່ຕ້ອງທົດສອບ.","The shop QR option has nothing to test."],details:["ລາຍລະອຽດ","Details"],
addT:["ເພີ່ມຊ່ອງທາງຮັບເງິນໃໝ່","Add a payment gateway"],
addLead:["ແຕ່ລະຊ່ອງທາງແມ່ນໄຟລ໌ JSON ສັ້ນໆ ທີ່ບອກເຄື່ອງວ່າຈະສ້າງ QR ແລະ ກວດການຈ່າຍແນວໃດ. ບໍ່ຕ້ອງແກ້ໂຄ້ດ.","Each gateway is a short JSON file that tells the device how to create a QR and check the payment. No code changes."],
addSteps:["<li>ເລີ່ມຈາກແບບຕົວຢ່າງທີ່ໃກ້ທີ່ສຸດ ຫຼື ເປີດອັນທີ່ມີຢູ່ແລ້ວ.</li><li>ປ່ຽນ <code>id</code>, <code>name</code>, URL ແລະ ບ່ອນອ່ານ QR / ສະຖານະ ຕາມເອກະສານ API ຂອງ gateway.</li><li>ກົດບັນທຶກ. ມັນຈະຂຶ້ນໃນລາຍການດ້ານເທິງ: ເລືອກມັນ, ໃສ່ key ແລ້ວກົດທົດສອບ.</li>",
"<li>Start from the closest template, or open an existing one.</li><li>Change <code>id</code>, <code>name</code>, the URLs and where to read the QR / status, following the gateway's API docs.</li><li>Save. It appears in the list above: pick it, enter the key and press Test.</li>"],
tplOwn:["ເຊີບເວີຂອງເຮົາ","Own server"],tplStatic:["QR ຮ້ານ","Shop QR"],open:["ເປີດ","Open"],newOne:["— ອັນໃໝ່ —","— new —"],
saveGw:["ບັນທຶກ","Save"],delGw:["ລົບ (ສະເພາະໃນບັດ SD)","Delete (SD card only)"],gwSaved:["ບັນທຶກແລ້ວ","Saved"],delAsk:["ລົບ {i}?","Delete {i}?"],
refT:["ຄ່າທີ່ໃຊ້ໄດ້ໃນ URL, headers ແລະ body","Values you can use in URL, headers and body"],
refRows:[[["{amount}","ຈຳນວນເງິນ ເຊັ່ນ 70000"],["{amount_minor}","ຈຳນວນໜ່ວຍນ້ອຍ (ສະຕາງ/cent)"],["{currency} {currency_lc}","LAK / lak"],["{ref}","ເລກລາຍການຂອງເຄື່ອງ"],["{desc}","ຄຳອະທິບາຍ (ASCII)"],["{key} {key_b64}","key / key ແບບ base64"],["{extra}","ຊ່ອງເສີມ ເຊັ່ນ ທະນາຄານ"],["{id}","id ທີ່ໄດ້ຕອນສ້າງ QR"],["path","ບ່ອນໃນຄຳຕອບ JSON ເຊັ່ນ data.isPaid"]],
[["{amount}","amount, e.g. 70000"],["{amount_minor}","amount in minor units (cents)"],["{currency} {currency_lc}","LAK / lak"],["{ref}","the device's sale number"],["{desc}","description (ASCII)"],["{key} {key_b64}","key / key as base64"],["{extra}","extra field, e.g. bank"],["{id}","id returned when the QR was created"],["path","place in the JSON reply, e.g. data.isPaid"]]],
conT:["ເຊື່ອມກັບລະບົບອື່ນ","Connect other systems"],
conLead:["ໃຫ້ລະບົບ POS, ເວັບ ຫຼື ແອັບຂອງຮ້ານ ສັ່ງເຄື່ອງນີ້ສະແດງ QR ແລະ ຮູ້ຜົນການຈ່າຍ. ລະບົບນັ້ນຕ້ອງຢູ່ໃນ WiFi ດຽວກັນ.","Let a POS, website or shop app tell this device to show a QR and get the result. That system must be on the same WiFi."],
addr:["ທີ່ຢູ່ຂອງເຄື່ອງ","Device address"],showK:["ສະແດງ","Show"],hideK:["ເຊື່ອງ","Hide"],copy:["ສຳເນົາ","Copy"],copied:["ສຳເນົາແລ້ວ","Copied"],
keyHint:["ສົ່ງໃນ header X-Api-Key (ຫຼື ?token=). Key ນີ້ໃຊ້ໄດ້ແຕ່ການຂາຍ: ປ່ຽນການຕັ້ງຄ່າບໍ່ໄດ້.","Send it in the X-Api-Key header (or ?token=). This key can only sell: it can't change settings."],
newKey:["ສ້າງ key ໃໝ່","Create a new key"],newKeyAsk:["ລະບົບທີ່ໃຊ້ key ເກົ່າຈະໃຊ້ບໍ່ໄດ້ອີກ. ສ້າງໃໝ່ບໍ່?","Systems using the old key will stop working. Create a new one?"],
cmdT:["ຄຳສັ່ງ","Commands"],
eps:[["POST","/api/sale","ສະແດງ QR. ສົ່ງ amount ແລະ order (ເລກບິນ POS, ບໍ່ບັງຄັບ)","Show a QR. Send amount and order (your POS bill number, optional)","-d amount=70000 -d order=POS-1001"],
["GET","/api/state","ສະຖານະ ແລະ ລາຍການປັດຈຸບັນ (sale.status: pending, paid, expired...)","Status and the current sale (sale.status: pending, paid, expired...)",""],
["POST","/api/cancel","ຍົກເລີກລາຍການປັດຈຸບັນ","Cancel the current sale",""],
["GET","/api/history","50 ລາຍການລ່າສຸດ","The last 50 sales",""],
["GET","/api/paid","ແຈ້ງວ່າໄດ້ຮັບເງິນ (ຈາກລະບົບອື່ນ). ໃສ່ ref ຫຼື amount ເພື່ອກວດ","Mark the sale paid (from another system). Add ref or amount to check it","PAID"]],
notifyT:["ສົ່ງຜົນໄປຫາ POS","Send results to your POS"],
notifyHint:["ເມື່ອລາຍການຈົບ (ຈ່າຍແລ້ວ, ຍົກເລີກ, ໝົດເວລາ) ເຄື່ອງຈະ POST JSON ໄປທີ່ URL ນີ້ ພ້ອມ header X-Api-Key. ປ່ອຍຫວ່າງຖ້າບໍ່ໃຊ້.","When a sale ends (paid, cancelled, expired) the device POSTs JSON to this URL with the X-Api-Key header. Leave empty if not used."],
example:["ຕົວຢ່າງທີ່ສົ່ງໄປ","Example of what is sent"],
devT:["ເຄື່ອງ","Device"],ver:["ເວີຊັນ","Version"],ram:["RAM ວ່າງ","Free RAM"],
calib:["ໜ້າຈໍສຳຜັດ","Touch screen"],calibHint:["ຖ້າກົດແລ້ວບໍ່ຖືກປຸ່ມ: ກົດປຸ່ມນີ້ ແລ້ວແຕະກາງເຄື່ອງໝາຍ + ໃຫ້ຄົບ 4 ຈຸດເທິງເຄື່ອງ.","If taps hit the wrong button: press this, then tap the centre of the 4 + marks on the device."],
calibBtn:["ປັບໜ້າຈໍສຳຜັດ","Calibrate the touch screen"],calibGo:["ແຕະກາງເຄື່ອງໝາຍ + ເທິງເຄື່ອງ","Tap the + marks on the device"],
passT:["ລະຫັດຜ່ານໜ້ານີ້","Password for this page"],newPass:["ລະຫັດໃໝ່ (ຜູ້ໃຊ້ admin)","New password (user admin)"],
fwT:["ອັບເດດເຟີມແວ","Update the firmware"],fwHint:["ເລືອກໄຟລ໌ firmware.bin. ຢ່າຖອດສາຍໄຟລະຫວ່າງອັບເດດ.","Choose firmware.bin. Don't unplug the device during the update."],
fwBtn:["ອັບເດດ","Update"],fwPick:["ເລືອກໄຟລ໌ firmware.bin ກ່ອນ","Choose firmware.bin first"],fwAsk:["ອັບເດດເຟີມແວດຽວນີ້?","Update the firmware now?"],
uploading:["ກຳລັງອັບໂຫລດ: ຢ່າຖອດສາຍໄຟ","Uploading: don't unplug"],fwOk:["ອັບເດດແລ້ວ. ເຄື່ອງກຳລັງເປີດໃໝ່","Updated. The device is restarting"],fwBad:["ອັບເດດບໍ່ສຳເລັດ","Update failed"],
sdT:["ບັດ micro SD","micro SD card"],sdOk:["ບັດ SD ໃຊ້ໄດ້. ເກັບສຽງ, ປະຫວັດການຂາຍ ແລະ ການຕັ້ງຄ່າ.","The SD card works. It holds the voice, sales history and settings."],
sdBad:["ອ່ານບັດ SD ບໍ່ໄດ້: ບໍ່ໄດ້ສຽບ ຫຼື ບໍ່ແມ່ນ FAT32.","Can't read the SD card: not inserted, or not FAT32."],
formatBtn:["ຟໍແມັດບັດ SD (ລົບທຸກຢ່າງ)","Format the SD card (erases everything)"],formatAsk:["ຟໍແມັດບັດ SD? ທຸກຢ່າງໃນບັດຈະຖືກລົບ.","Format the SD card? Everything on it will be erased."],
formatting:["ກຳລັງຟໍແມັດ...","Formatting..."],formatted:["ຟໍແມັດແລ້ວ ແລະ ຕິດຕັ້ງສຽງໃຫ້ແລ້ວ","Formatted, voice files installed"],
restartT:["ເປີດເຄື່ອງໃໝ່","Restart"],restartBtn:["ເປີດເຄື່ອງໃໝ່","Restart the device"],restartAsk:["ເປີດເຄື່ອງໃໝ່ດຽວນີ້?","Restart the device now?"],
offline:["ຕິດຕໍ່ເຄື່ອງບໍ່ໄດ້","Can't reach the device"],err:["ຜິດພາດ","Error"]};
const $=id=>document.getElementById(id);
let L=new URLSearchParams(location.search).get('lang')||localStorage.getItem('lang')||'lo',cfg={},st={},gws=[],keyShown=false;
const t=(k,v)=>{let s=(T[k]||[k,k])[L=='en'?1:0];if(v)for(const x in v)s=s.split('{'+x+'}').join(v[x]);return s};
const esc=s=>String(s==null?'':s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function applyLang(){document.documentElement.lang=L;
 document.querySelectorAll('[data-l]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.l==L));
 document.querySelectorAll('[data-t]').forEach(e=>{const v=t(e.dataset.t,{a:esc(st.hotspot||'CYD-Pay')});if(e.hasAttribute('data-html'))e.innerHTML=v;else e.textContent=v});
 $('refBody').innerHTML=T.refRows[L=='en'?1:0].map(r=>`<tr><td><code>${r[0]}</code></td><td>${r[1]}</td></tr>`).join('');
 $('wifiPass').placeholder=cfg.hasWifiPass?t('unchanged'):'';$('adminPass').placeholder=t('unchanged');
 $('keyShow').textContent=t(keyShown?'hideK':'showK');
 render();renderGws();eps();history()}
document.querySelectorAll('[data-l]').forEach(b=>b.onclick=()=>{L=b.dataset.l;localStorage.setItem('lang',L);applyLang()});
function toast(m){const e=$('toast');e.textContent=m;e.style.display='block';e.classList.remove('show');void e.offsetWidth;e.classList.add('show');clearTimeout(e._t);e._t=setTimeout(()=>e.style.display='none',3500)}
function go(tab){if(!document.querySelector(`section[data-tab="${tab}"]`))tab='home';
 document.querySelectorAll('section[data-tab]').forEach(s=>s.classList.toggle('on',s.dataset.tab==tab));
 document.querySelectorAll('nav button').forEach(b=>b.dataset.go==tab?b.setAttribute('aria-current','page'):b.removeAttribute('aria-current'));
 $('hdr').classList.toggle('slim',tab!='home');scrollTo(0,0);location.hash=tab}
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>go(b.dataset.go));
const lak=()=>(st.currency||cfg.currency)!='THB';
const fmt=v=>lak()?Math.round(v).toLocaleString('en-US'):Number(v).toLocaleString('en-US',{minimumFractionDigits:2,maximumFractionDigits:2});
const unit=()=>lak()?(L=='en'?'kip':'ກີບ'):'฿';
async function post(u,body){const o={method:'POST'};if(body!==undefined)o.body=typeof body=='string'?body:new URLSearchParams(body);
 const r=await fetch(u,o);let j={};try{j=await r.json()}catch(e){}
 if(!r.ok||j.ok===false){toast(t('err')+': '+(j.error||r.status));throw j}refresh();return j}
const sig=r=>r>=-60?t('sigGood'):r>=-75?t('sigOk'):t('sigBad');
function dot(id,c){$(id).className='dot '+c}
function render(){if(!st.sale)return;const s=st.sale;
 $('shop').textContent=st.shop||'CYD Pay';$('today').textContent=fmt(st.todayTotal||0);$('cur').textContent=unit();
 $('cnt').textContent=(st.todayCount||0)+' '+t('sales');
 $('noWifi').classList.toggle('hide',st.wifiMode=='online');$('notReady').classList.toggle('hide',!!st.configured||st.wifiMode!='online');
 const m=st.wifiMode;if(m!='online'&&!render.helped){render.helped=1;$('wifiHelp').open=true}$('hWifi').textContent=m=='online'?(st.ssid||t('online')):t(m=='connecting'?'connecting':'hotspot');dot('hWifiD',m=='online'?(st.rssi<-78?'warn':'ok'):m=='connecting'?'warn':'bad');
 const g=gws.find(x=>x.id==st.gateway);$('hGw').textContent=st.configured?(g?g.name:st.gateway):t('notSet');dot('hGwD',st.configured?'ok':'bad');
 $('hPush').textContent=t(st.push?'on':'off');dot('hPushD',st.push?'ok':'');
 $('hSd').textContent=t(st.sd?'okSd':'badSd');dot('hSdD',st.sd?'ok':'bad');
 const b=$('sale'),open=['pending','creating','checking'].includes(s.status);
 if(s.status=='idle'){b.className='sale idle';b.textContent=t('idle')}
 else{b.className='sale '+(open?'pending':s.status=='paid'?'paid':s.status=='failed'?'bad':'idle');
  const tl=s.status=='pending'?' · '+t('left')+' '+Math.floor(s.secondsLeft/60)+':'+String(s.secondsLeft%60).padStart(2,'0'):'';
  b.innerHTML=`<div class="s">${t(s.status)}${s.late?' ('+t('late')+')':''}</div><div class="amt num">${fmt(s.amount)} ${unit()}</div><div class="hint num">#${esc(s.ref)}${s.order?' · POS '+esc(s.order):''}${tl}${s.error?' · '+esc(s.error):''}</div>`}
 $('saleBtns').classList.toggle('hide',!open);$('confirmBtn').classList.toggle('hide',!!s.auto);
 // setup steps
 $('st1').classList.toggle('done',m=='online');$('st2').classList.toggle('done',!!(cfg.shopName&&cfg.shopName!='My Shop'));
 $('st3').classList.toggle('done',!!st.configured);$('st4').classList.toggle('done',!!st.voiceFiles);
 $('wifiNow').innerHTML=m=='online'?t('wifiOn',{s:esc(st.ssid),r:sig(st.rssi)+' ('+st.rssi+' dBm)'}):t('wifiOff',{a:esc(st.hotspot)});
 $('s3now').innerHTML=st.configured?t('s3ok',{g:esc(g?g.name:st.gateway)}):t('s3no');
 $('voiceInfo').textContent=t(st.voiceFiles?'voiceOk':'voiceNo');
 $('devInfo').innerHTML=`${t('ver')} <b>${esc(st.version)}</b><br>${t('ram')} ${Math.round(st.heap/1024)} KB<br>IP ${esc(st.ip)}`;
 $('sdInfo').textContent=t(st.sd?'sdOk':'sdBad');$('addr1').textContent='http://'+(st.ip||'')}
async function refresh(){try{st=await (await fetch('/api/state')).json();render()}catch(e){$('hWifi').textContent=t('offline');dot('hWifiD','bad')}}
async function history(){try{const j=await (await fetch('/api/history')).json();
 $('hist').innerHTML=j.items.length?j.items.slice(0,15).map(r=>`<li><div>${esc(r.time.slice(5))}<div class="m">#${esc(r.ref)} · ${t(r.status)}${r.method.startsWith('late')?' · '+t('late'):''}</div></div><div class="a num ${r.status=='paid'?'paid':'other'}">${fmt(r.amount)}</div></li>`).join(''):`<li class="m">${t('none')}</li>`}catch(e){}}
async function newSale(){const a=$('amount').value.replace(/[^0-9.]/g,'');if(!(parseFloat(a)>0))return toast(t('needAmt'));
 await post('/api/sale',{amount:a});$('amount').value='';toast(t('shown'))}
$('amount').addEventListener('input',e=>{const v=e.target.value.replace(/[^0-9]/g,'');if(lak())e.target.value=v?(+v).toLocaleString('en-US'):''});
async function confirmPaid(){if(confirm(t('confirmAsk'))){await post('/api/confirm');history()}}
// ---- settings
const F=['shopName','currency','gateway','gatewayExtra','qrTemplate','wifiSsid','qrTimeoutSec','volume','voicePack','notifyUrl'],B=['sound','voice','allowManualConfirm'];
async function loadCfg(){gws=await (await fetch('/api/gateways')).json();cfg=await (await fetch('/api/config')).json();
 F.forEach(k=>{if(cfg[k]!==undefined)$(k).value=cfg[k]});B.forEach(k=>$(k).checked=!!cfg[k]);$('volv').textContent=cfg.volume;
 $('profSel').innerHTML=`<option value="">${t('newOne')}</option>`+gws.map(g=>`<option value="${esc(g.id)}">${esc(g.id)}</option>`).join('');
 applyLang();gwUi(true);qrInfo()}
function renderGws(){if(!gws.length)return;const cur=$('gateway').value;
 $('gws').innerHTML=gws.map(g=>`<label class="gw"><input type="radio" name="gw" value="${esc(g.id)}" ${g.id==cur?'checked':''}><span><b>${esc(g.name)}</b><span class="src">${t(g.source=='builtin'?'builtin':'fromSd')}</span></span></label>`).join('');
 document.querySelectorAll('input[name=gw]').forEach(r=>r.onchange=()=>{$('gateway').value=r.value;gwUi()})}
function gwUi(keep){const g=gws.find(x=>x.id==$('gateway').value)||{},f=g.fields||{},stat=g.type=='static';
 $('gwHttp').classList.toggle('hide',stat);$('gwStatic').classList.toggle('hide',!stat);
 $('keyLabel').textContent=(f.key&&f.key.label)||'Secret key';
 $('gatewayKey').placeholder=cfg.hasGatewayKey&&g.id==cfg.gateway?t('keyIsSet'):t('keyPaste');
 $('extraBox').classList.toggle('hide',!f.extra);
 if(f.extra){$('extraLabel').textContent=f.extra.label;if(!keep||!$('gatewayExtra').value)$('gatewayExtra').value=(keep&&$('gatewayExtra').value)||f.extra.default||''}}
async function save(quiet){const d={};F.forEach(k=>d[k]=$(k).value);B.forEach(k=>d[k]=$(k).checked);d.qrTimeoutSec=+d.qrTimeoutSec;d.volume=+d.volume;
 ['wifiPass','adminPass','gatewayKey'].forEach(k=>{if($(k).value)d[k]=$(k).value});
 const j=await post('/api/config',JSON.stringify(d));['wifiPass','adminPass','gatewayKey'].forEach(k=>$(k).value='');
 if(!quiet)toast(t(j.restarting?'savedWifi':'saved'));
 if(j.restarting)setTimeout(()=>location.reload(),20000);else loadCfg()}
async function scan(){toast(t('scanning'));const j=await (await fetch('/api/scan')).json();
 $('nets').innerHTML=j.networks.length?j.networks.map(n=>`<button aria-pressed="${n.ssid==$('wifiSsid').value}" data-s="${esc(n.ssid)}"><span>${esc(n.ssid)}</span><span class="sig">${sig(n.rssi)}</span></button>`).join(''):`<p class="hint">${t('noNets')}</p>`;
 document.querySelectorAll('#nets button').forEach(b=>b.onclick=()=>{$('wifiSsid').value=b.dataset.s;document.querySelectorAll('#nets button').forEach(x=>x.setAttribute('aria-pressed',x==b));$('wifiPass').focus()})}
async function testVoice(){await save(true);post('/api/testvoice',{amount:70000});toast(t('speaking'))}
async function testGw(){await save(true);const box=$('gwTest');box.innerHTML=`<div class="result wait">${t('testing')}</div>`;
 try{const j=await (await fetch('/api/gateway/test',{method:'POST',body:new URLSearchParams({amount:1000})})).json();
  const e=j.error||'',why=j.note?t('wStatic'):e.includes('401')?t('w401'):e.includes('403')?t('w403'):/WiFi|-1|-100/.test(e)?t('wNet'):esc(e);
  box.innerHTML=`<div class="result ${j.ok?'ok':'bad'}"><b>${t(j.ok?'testOk':'testBad')}</b>${j.ok?'':'<div>'+why+'</div>'}</div><details class="help"><summary>${t('details')}</summary><pre>${esc(JSON.stringify(j,null,2))}</pre></details>`}
 catch(e){box.innerHTML=`<div class="result bad">${t('offline')}</div>`}}
// static bank QR
function tlv(s){const o={};let i=0;while(i+4<=s.length){const g=s.substr(i,2),l=+s.substr(i+2,2);if(isNaN(l))return null;o[g]=s.substr(i+4,l);i+=4+l}return i==s.length?o:null}
function qrInfo(){const v=$('qrTemplate').value.trim();if(!v){$('qrInfo').textContent='';return}const o=tlv(v);
 $('qrInfo').innerHTML=o&&o['00']=='01'?'✓ '+t('qrOk')+(o['59']?' · '+t('qrShop')+': <b>'+esc(o['59'])+'</b>':''):t('qrBad')}
$('qrTemplate').addEventListener('input',qrInfo);
async function readQrImage(inp){const f=inp.files[0];if(!f)return;toast(t('reading'));const img=await createImageBitmap(f);let v=null;
 try{if('BarcodeDetector'in window){const r=await new BarcodeDetector({formats:['qr_code']}).detect(img);if(r.length)v=r[0].rawValue}}catch(e){}
 if(!v){try{if(!window.jsQR)await new Promise((ok,no)=>{const s=document.createElement('script');s.src='https://cdn.jsdelivr.net/npm/jsqr@1.4.0/dist/jsQR.js';s.onload=ok;s.onerror=no;document.head.appendChild(s)});
  const c=document.createElement('canvas'),k=Math.min(1,1200/Math.max(img.width,img.height));c.width=img.width*k;c.height=img.height*k;const x=c.getContext('2d');x.drawImage(img,0,0,c.width,c.height);
  const r=jsQR(x.getImageData(0,0,c.width,c.height).data,c.width,c.height);if(r)v=r.data}catch(e){}}
 if(v){$('qrTemplate').value=v;qrInfo();toast(t('readOk'))}else toast(t('readBad'))}
// gateway profiles
const TPL={own:{id:"own-server",name:"My server",type:"http",fields:{key:{label:"API key"},extra:{label:"Server address",default:"https://pay.example.com"}},
 create:{method:"POST",url:"{extra}/api/qr",headers:{Authorization:"Bearer {key}","Content-Type":"application/json"},body:"{\"amount\":{amount},\"currency\":\"{currency}\",\"ref\":\"{ref}\"}",qr:"qr",id:"id",error:"message"},
 status:{method:"GET",url:"{extra}/api/qr/{id}",headers:{Authorization:"Bearer {key}"},every:3,paid:{path:"status",is:["paid","PAID"]},expired:{path:"status",is:"expired"},failed:{path:"status",is:"failed"}}},
 stripe:{id:"stripe-promptpay",name:"Stripe - PromptPay (THB)",type:"http",fields:{key:{label:"Stripe secret key"},extra:{label:"Billing email"}},
 create:{method:"POST",url:"https://api.stripe.com/v1/payment_intents",headers:{Authorization:"Bearer {key}","Content-Type":"application/x-www-form-urlencoded"},
  body:"amount={amount_minor}&currency=thb&confirm=true&payment_method_types[]=promptpay&payment_method_data[type]=promptpay&payment_method_data[billing_details][email]={extra}&metadata[ref]={ref}",
  qr:"next_action.promptpay_display_qr_code.data",id:"id",error:"error.message"},
 status:{method:"GET",url:"https://api.stripe.com/v1/payment_intents/{id}",headers:{Authorization:"Bearer {key}"},every:3,paid:{path:"status",is:"succeeded"},failed:{path:"status",is:"canceled"}}},
 static:{id:"my-bank-qr",name:"My bank QR",type:"static",fields:{}}};
function tpl(k){$('profSel').value='';$('profJson').value=JSON.stringify(TPL[k],null,2);$('profJson').focus()}
async function loadProf(){const id=$('profSel').value;if(!id)return tpl('own');$('profJson').value=await (await fetch('/api/gateway?id='+encodeURIComponent(id))).text()}
async function saveProf(){await post('/api/gateway',$('profJson').value);toast(t('gwSaved'));loadCfg()}
async function delProf(){const id=$('profSel').value;if(id&&confirm(t('delAsk',{i:id}))){await post('/api/gateway/delete?id='+encodeURIComponent(id));loadCfg()}}
// connect
function showKey(){keyShown=!keyShown;$('apiKey').textContent=keyShown?cfg.apiToken:'••••••••';$('keyShow').textContent=t(keyShown?'hideK':'showK');eps()}
async function copy(s){try{await navigator.clipboard.writeText(s)}catch(e){const a=document.createElement('textarea');a.value=s;document.body.appendChild(a);a.select();document.execCommand('copy');a.remove()}toast(t('copied'))}
async function newKey(){if(!confirm(t('newKeyAsk')))return;const a=new Uint8Array(8);crypto.getRandomValues(a);
 const k=[...a].map(x=>x.toString(16).padStart(2,'0')).join('');await post('/api/config',JSON.stringify({apiToken:k}));cfg.apiToken=k;keyShown=true;showKey();showKey()}
function eps(){if(!cfg.apiToken)return;const base='http://'+(st.ip||'192.168.1.50'),key=keyShown?cfg.apiToken:'YOUR_API_KEY';
 $('eps').innerHTML=T.eps.map(e=>{const cmd=e[4]=='PAID'?`curl "${base}/api/paid?token=${key}&amount=70000"`:`curl${e[0]=='POST'?' -X POST':''} -H "X-Api-Key: ${key}" ${base}${e[1]}${e[4]?' '+e[4]:''}`;
  return `<div class="ep"><div><span class="verb">${e[0]}</span><code>${e[1]}</code></div><p class="hint">${L=='en'?e[3]:e[2]}</p><pre>${esc(cmd)}</pre></div>`}).join('')}
// device
async function formatSd(){if(!confirm(t('formatAsk')))return;toast(t('formatting'));await post('/api/formatsd');toast(t('formatted'))}
async function ota(){const f=$('fw').files[0];if(!f)return toast(t('fwPick'));if(!confirm(t('fwAsk')))return;toast(t('uploading'));
 const fd=new FormData();fd.append('fw',f,f.name);const r=await fetch('/update',{method:'POST',body:fd});toast(t(r.ok?'fwOk':'fwBad'));if(r.ok)setTimeout(()=>location.reload(),15000)}
applyLang();go(location.hash.slice(1));refresh().then(loadCfg);history();setInterval(refresh,2000);setInterval(history,10000);
</script></body></html>)HTML";
