// The page at /setup: a freshly built quad's flight controller set up step by step, from "it runs
// ArduCopter" to "ready for its first hover". Upright, for a phone or a laptop, in the colours and
// fonts of the flying page; it fetches nothing from outside. What it shows comes from /su, what it
// asks for goes to /suc; the engine behind both is core/setup.cpp, which keeps every rule (it never
// arms, it turns a motor only in ArduPilot's motor test, after the propellers are said to be off).
#pragma once
#include <pgmspace.h>

static const char SETUP_PAGE[] PROGMEM = R"SETUP(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#0c1b23">
<title>HF150 set-up</title>
<style>
@font-face{font-family:CP;font-weight:500;src:url(/f/cp500.woff2) format('woff2');font-display:swap}
@font-face{font-family:CP;font-weight:600;src:url(/f/cp600.woff2) format('woff2');font-display:swap}
@font-face{font-family:MO;font-weight:500;src:url(/f/mo500.woff2) format('woff2');font-display:swap}
:root{--y:#E7E43E;--g:#69E77F;--r:#ff8f8f;--rd:#e5484d;--dim:#9db1af;--card:rgba(255,255,255,.115);--dk:#1b2410;--well:rgba(4,16,20,.5);
--cp:CP,'Chakra Petch',ui-sans-serif,system-ui,sans-serif;--mo:MO,Montserrat,ui-sans-serif,system-ui,sans-serif;--mono:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
body{min-height:100vh;color:#fff;font:500 14px/1.5 var(--mo);background:radial-gradient(70% 60% at 0 0,#0a4a52 0,rgba(10,74,82,0) 70%),radial-gradient(60% 55% at 100% 100%,#4b5b2c 0,rgba(75,91,44,0) 70%),#0c1b23;background-attachment:fixed}
main{max-width:880px;margin:0 auto;padding:14px 14px 110px;display:flex;flex-direction:column;gap:12px}
button{border:0;cursor:pointer;font:inherit;color:inherit;background:none}
.head{display:flex;align-items:center;gap:12px}
.tile{flex:none;width:44px;height:44px;border-radius:13px;background:var(--card);display:grid;place-items:center;color:#fff;text-decoration:none}
.tile svg{width:21px;height:21px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}
.tile.back{width:auto;padding:0 15px 0 11px;display:flex;align-items:center;gap:7px;box-shadow:inset 0 0 0 1.5px rgba(231,228,62,.55);font:600 13px/1 var(--cp);letter-spacing:.12em}
.tile.back svg{color:var(--y);stroke-width:2.1}
.ttl{flex:1;min-width:0}
.ttl b{display:block;font:600 20px/1.1 var(--cp);letter-spacing:.08em;text-transform:uppercase}
.ttl span{font:500 12px/1.2 var(--mo);letter-spacing:.06em;color:var(--dim)}
.pill{flex:none;height:32px;display:flex;align-items:center;gap:7px;padding:0 13px;border-radius:16px;background:rgba(8,24,28,.62);font:600 12px/1 var(--cp);letter-spacing:.05em;white-space:nowrap}
.pill i{width:8px;height:8px;border-radius:50%;background:var(--dim)}
.prog{display:grid;grid-template-columns:repeat(9,minmax(0,1fr));gap:5px;list-style:none}
.prog li{min-width:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;height:52px;padding:0 2px;border-radius:12px;background:var(--card);font:600 9.5px/1 var(--cp);letter-spacing:.06em;text-transform:uppercase;color:var(--dim);white-space:nowrap;overflow:hidden;cursor:pointer}
.prog li i{flex:none;width:22px;height:22px;border-radius:50%;display:grid;place-items:center;background:rgba(255,255,255,.14);font:600 11px/1 var(--cp);font-style:normal;color:#fff}
.prog li.ok{color:#fff}.prog li.ok i{background:var(--g);color:#06210c}
.prog li.warn i{background:var(--y);color:var(--dk)}
.prog li.bad i{background:var(--rd);color:#fff}
.prog li.now{background:var(--y);color:var(--dk)}.prog li.now i{background:var(--dk);color:var(--y)}
.prog li.open{box-shadow:inset 0 0 0 1.5px rgba(231,228,62,.7)}
.step{padding:16px;border-radius:16px;background:var(--card);display:flex;flex-direction:column;gap:12px}
.step.now{box-shadow:0 0 0 1.5px rgba(231,228,62,.6)}
.step h2{display:flex;align-items:center;gap:10px;font:600 17px/1.2 var(--cp);letter-spacing:.06em;text-transform:uppercase}
.step h2 .n{flex:none;width:30px;height:30px;border-radius:50%;display:grid;place-items:center;background:var(--y);color:var(--dk);font:600 14px/1 var(--cp);font-style:normal}
.step h2 span{flex:1}
.tag{font:600 10px/1 var(--cp);letter-spacing:.14em;font-style:normal;padding:5px 8px;border-radius:7px;background:rgba(255,255,255,.1);color:var(--dim);white-space:nowrap}
.tag:empty{display:none}
.tag.ok{background:rgba(105,231,127,.16);color:var(--g)}.tag.bad{background:rgba(229,72,77,.2);color:var(--r)}.tag.warn{background:rgba(231,228,62,.16);color:var(--y)}.tag.now{background:rgba(231,228,62,.16);color:var(--y)}
.why{color:#dfe9e7}
.sub{color:var(--dim);font-size:12.5px}
.ask{font:600 18px/1.35 var(--cp);letter-spacing:.03em;color:#fff}
.ask.y{color:var(--y)}
.row{display:flex;gap:10px;flex-wrap:wrap;align-items:center}
.btn{min-height:46px;padding:0 20px;border-radius:13px;background:var(--y);color:var(--dk);font:600 13px/1 var(--cp);letter-spacing:.09em;text-transform:uppercase}
.btn.q{background:rgba(255,255,255,.14);color:#fff}
.btn.g{background:var(--g);color:#06210c}
.btn.red{background:var(--rd);color:#fff}
.btn:active{filter:brightness(1.12)}
.btn:disabled{opacity:.35;cursor:default}
.btn.sm{min-height:36px;padding:0 13px;font-size:11.5px}
.res{padding:11px 14px;border-radius:12px;background:var(--well)}
.res b{display:block;font:600 14.5px/1.3 var(--cp);letter-spacing:.04em}
.res span{display:block;margin-top:3px;color:#dfe9e7}
.res.bad b{color:var(--r)}.res.ok b{color:var(--g)}.res.warn b{color:var(--y)}
.res:empty{display:none}
.msg{padding:10px 13px;border-radius:12px;background:rgba(231,228,62,.12);color:var(--y);font:600 13px/1.4 var(--cp);letter-spacing:.02em}
.msg.i{background:rgba(255,255,255,.08);color:#e8f0ee}
.msg:empty{display:none}
.err{padding:12px 14px;border-radius:12px;background:rgba(229,72,77,.22);color:#ffd4d4;font:600 13.5px/1.4 var(--cp)}
.err:empty{display:none}
.live{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px}
.live div{padding:10px 12px;border-radius:12px;background:var(--well);min-width:0}
.live small{display:block;font:600 9.5px/1 var(--cp);letter-spacing:.14em;text-transform:uppercase;color:var(--dim);margin-bottom:6px}
.live b{display:block;font:600 16px/1.25 var(--cp);letter-spacing:.03em;word-break:break-word}
.big{font:600 40px/1 var(--cp);letter-spacing:.02em}
.big i{font-size:16px;font-style:normal;color:var(--dim);margin-left:4px}
.cards{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px}
.cd{padding:13px 14px;border-radius:14px;background:var(--well);display:flex;flex-direction:column;gap:8px}
.cd h3{display:flex;align-items:center;gap:8px;font:600 14px/1.2 var(--cp);letter-spacing:.06em;text-transform:uppercase}
.cd h3 span{flex:1}
.cd p{font-size:12.5px;color:#d3dedc}
.cd .cnt{font:600 11.5px/1.3 var(--cp);letter-spacing:.04em;color:var(--dim)}
.cd.done{box-shadow:inset 0 0 0 1.5px rgba(105,231,127,.45)}
.cd.done .cnt{color:var(--g)}
.lines{display:grid;grid-template-columns:1fr auto auto;gap:5px 12px;font:500 12px/1.4 var(--mono);align-items:start}
.lines .w{grid-column:1/-1;font:500 11.5px/1.4 var(--mo);color:var(--dim);margin:-3px 0 3px}
.lines .st{font-family:var(--cp);font-weight:600}
.st.s1,.st.s4{color:var(--g)}.st.s2{color:var(--y)}.st.s3{color:var(--dim)}.st.s5{color:var(--r)}
.tchips{display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:5px}
.tchips button{height:36px;border-radius:10px;background:var(--well);font:600 9.5px/1 var(--cp);letter-spacing:.06em;text-transform:uppercase;color:var(--dim);padding:0 2px}
.tchips button.ok{color:var(--g)}.tchips button.ok:before{content:'✓ '}
.tchips button.now{background:var(--y);color:var(--dk)}.tchips button.now.ok:before{content:'✓ '}
.task{padding:15px;border-radius:15px;background:var(--well);display:flex;flex-direction:column;gap:11px}
.task h3{display:flex;align-items:center;gap:8px;font:600 13px/1.2 var(--cp);letter-spacing:.1em;text-transform:uppercase;color:var(--dim)}
.task h3 span{flex:1}
.q{font:600 16px/1.35 var(--cp);letter-spacing:.02em;margin-top:4px}
.opts{display:flex;flex-wrap:wrap;gap:8px}
.opts button{flex:1;min-width:130px;min-height:54px;padding:10px 13px;border-radius:13px;background:rgba(255,255,255,.1);display:flex;align-items:center;gap:11px;font:600 13.5px/1.25 var(--cp);letter-spacing:.03em;text-align:left}
.opts button svg{flex:none;width:36px;height:36px}
.opts button.right{background:rgba(105,231,127,.18);box-shadow:inset 0 0 0 1.5px var(--g)}
.opts button.wrong{background:rgba(229,72,77,.16);box-shadow:inset 0 0 0 1.5px rgba(229,72,77,.6)}
.bigpos{display:grid;grid-template-columns:160px minmax(0,1fr);gap:16px;align-items:center;padding:12px;border-radius:14px;background:var(--well)}
.bigpos svg{width:160px;height:128px;display:block}
.btn.big2{min-height:56px;font-size:14px;padding:0 24px}
.pos{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:6px}
.pos div{position:relative;padding:6px 4px 7px;border-radius:10px;background:rgba(4,16,20,.3);display:flex;flex-direction:column;align-items:center;gap:4px;font:600 10.5px/1.2 var(--cp);letter-spacing:.05em;text-transform:uppercase;color:var(--dim);text-align:center}
.pos svg{width:52px;height:42px;opacity:.75}
.pos i{position:absolute;top:4px;left:6px;font:600 10px/1 var(--cp);font-style:normal;color:var(--dim)}
.pos div.now{background:rgba(231,228,62,.2);box-shadow:inset 0 0 0 1.5px var(--y);color:var(--y)}.pos div.now svg{opacity:1}
.pos div.done{color:var(--g)}.pos div.done i:after{content:' ✓'}
.duo{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:12px;align-items:center}
.gauge{width:100%;max-width:220px;aspect-ratio:1;justify-self:center}
.quad{width:100%;max-width:300px;justify-self:center;touch-action:manipulation}
.quad .m{cursor:default}
.quad .m circle.d{fill:rgba(255,255,255,.12);stroke:rgba(255,255,255,.45);stroke-width:2}
.quad .m.lit circle.d{fill:rgba(231,228,62,.25);stroke:var(--y);stroke-width:3}
.quad .m.ok circle.d{stroke:var(--g);stroke-width:3}
.quad .m.pick circle.d{fill:var(--y);stroke:var(--y)}
.quad text{font:600 13px var(--cp);fill:#fff;text-anchor:middle;dominant-baseline:central;pointer-events:none}
.quad .m.pick text{fill:var(--dk)}
.turn{display:flex;gap:10px;flex-wrap:wrap}
.turn button{flex:1;min-width:120px;min-height:64px;border-radius:16px;background:rgba(255,255,255,.12);display:flex;align-items:center;justify-content:center;gap:10px;font:600 13px/1.1 var(--cp);letter-spacing:.06em;text-transform:uppercase}
.turn button svg{width:30px;height:30px;fill:none;stroke:currentColor;stroke-width:2.2;stroke-linecap:round;stroke-linejoin:round}
.turn button.pick{background:var(--y);color:var(--dk)}
.bars{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:8px}
.bars div{padding:9px 8px;border-radius:12px;background:var(--well);text-align:center}
.bars small{display:block;font:600 9.5px/1 var(--cp);letter-spacing:.12em;text-transform:uppercase;color:var(--dim)}
.bars b{display:block;margin-top:5px;font:600 15px/1 var(--cp)}
.bars i{display:block;height:6px;margin-top:7px;border-radius:3px;background:rgba(255,255,255,.12);overflow:hidden}
.bars i u{display:block;height:100%;width:0;background:var(--g)}
.meter{height:10px;border-radius:5px;background:rgba(255,255,255,.12);overflow:hidden}
.meter u{display:block;height:100%;width:0;background:var(--y);transition:width .3s}
.safe{padding:12px 14px;border-radius:14px;background:rgba(229,72,77,.16);box-shadow:inset 0 0 0 1.5px rgba(229,72,77,.5);display:flex;flex-direction:column;gap:9px}
.safe b{font:600 14px/1.3 var(--cp);letter-spacing:.05em;color:#ffd4d4;text-transform:uppercase}
.chk{display:flex;align-items:center;gap:12px;font:600 14px/1.3 var(--cp);cursor:pointer}
.chk input{width:26px;height:26px;accent-color:#E7E43E;flex:none}
input.num{width:110px;height:44px;border:0;border-radius:12px;background:var(--well);color:#fff;padding:0 12px;font:600 16px var(--cp);outline:none}
#stopbar{position:fixed;left:0;right:0;bottom:0;padding:12px 14px calc(12px + env(safe-area-inset-bottom));background:rgba(12,27,35,.94);display:none;z-index:5}
#stopbar.on{display:block}
#stopbar button{display:block;width:100%;max-width:880px;margin:0 auto;height:62px;border-radius:16px;background:var(--rd);color:#fff;font:600 20px/1 var(--cp);letter-spacing:.14em}
#note{position:fixed;left:50%;bottom:92px;transform:translateX(-50%);max-width:92%;padding:10px 15px;border-radius:14px;background:rgba(9,26,30,.96);box-shadow:0 0 0 1.5px rgba(231,228,62,.5);font:600 13px/1.35 var(--cp);display:none;z-index:6;text-align:center}
#note.on{display:block}
details summary{cursor:pointer;font:600 12px/1 var(--cp);letter-spacing:.14em;text-transform:uppercase;color:var(--dim);list-style:none}
details summary::-webkit-details-marker{display:none}
details summary:after{content:' +'}details[open] summary:after{content:' -'}
details[open] summary{margin-bottom:10px}
pre{font:500 12px/1.55 var(--mono);color:var(--dim);white-space:pre-wrap;word-break:break-word}
.list{display:flex;flex-direction:column;gap:6px}
.list div{display:grid;grid-template-columns:26px 1fr;gap:10px;align-items:start;padding:8px 10px;border-radius:11px;background:var(--well);cursor:pointer}
.list i{width:24px;height:24px;border-radius:50%;display:grid;place-items:center;background:rgba(255,255,255,.14);font:600 11px/1 var(--cp);font-style:normal}
.list .ok i{background:var(--g);color:#06210c}.list .bad i{background:var(--rd)}.list .warn i{background:var(--y);color:var(--dk)}
.list b{display:block;font:600 13px/1.3 var(--cp);letter-spacing:.04em}
.list span{display:block;font-size:12px;color:var(--dim);word-break:break-word}
a.lk{color:var(--y)}
@media (max-width:420px){.bigpos{grid-template-columns:120px minmax(0,1fr);gap:12px}.bigpos svg{width:120px;height:96px}}
.tchips button,.prog li,.list div{cursor:default}
#nextline{margin-top:14px}
@media (max-width:620px){.tchips{grid-template-columns:repeat(4,minmax(0,1fr))}.cards,.duo{grid-template-columns:1fr}.live{grid-template-columns:1fr 1fr}.prog li{height:40px}.prog li b{display:none}.big{font-size:34px}.pos svg{width:54px;height:40px}}
</style></head><body><main>
<div class="head">
 <a class="tile back" href="/" aria-label="Back to flying"><svg viewBox="0 0 24 24"><path d="M19 12H5m6-6-6 6 6 6"/></svg><span>FLY</span></a>
 <div class="ttl"><b id="qname">HF150</b><span>set-up, step by step</span></div>
 <div class="pill"><i id="dot"></i><span id="pill">...</span></div>
</div>
<ol class="prog" id="prog"></ol>
<section class="step now" id="stage"></section>
<section class="step"><details id="sen"><summary>Flow sensor: <span id="sen_s">-</span></summary>
 <p class="sub" id="sen_p"></p>
 <div class="row"><button class="btn q sm" id="sen_b">-</button></div>
 <p class="sub" id="sen_m"></p>
</details></section>
<section class="step"><details id="all"><summary>All steps and their results</summary><div class="list" id="list"></div></details></section>
<section class="step"><details><summary>Messages from the flight controller</summary><pre id="log"></pre></details></section>
<section class="step"><details><summary>For instructors</summary>
 <div class="row"><a class="btn q sm" href="/su/report" target="_blank">Report</a><a class="btn q sm" href="/su/backup" download="hf150_before_setup.param">Values before set-up (.param)</a></div>
</details></section>
</main>
<div id="stopbar"><button id="stopb">STOP MOTORS</button></div>
<div id="note"></div>
<script>
const $=id=>document.getElementById(id);
const STEPS=[['Connect','Meet your flight controller'],['Configure','Configure your flight controller'],['Tilt','Which way is up'],['Six sides','Lay it on all six sides'],['Level','How square the board sits'],['Sensors','Height and flow sensor'],['Battery','The battery'],['Motors','Motor order and direction'],['Pre-arm','Pre-arm checks']];
// The eight decisions of step 2. Each is about the participant's own quad: what it looks like, what
// is plugged in where, what it should do when something goes wrong. A right answer sends that part
// of the set-up to the flight controller (one card of the engine); a wrong one says why, and sends nothing.
const TASKS=[
 ['Shape',[['What shape is your quad, seen from above?',[['Four arms in an X',1,'x'],['Four arms in a +','Look again from above, camera end to the front: the arms point to the corners, like an X.','p'],['Six arms','Count the motors: there are four.','h']]],
  ['Look at the flight controller: where does the small arrow printed on it point?',[['To the front-right corner',1],['Straight to the front','On these quads the flight controller sits turned, so that its arrow points to the front-right corner. If yours really points straight ahead, call an instructor before you go on.'],['Somewhere else','Its arrow should point to the front-right corner (the camera end is the front). If it points anywhere else, call an instructor before you go on.']]]],
  'It now knows it is a quadcopter in an X, which motor sits at which corner, and how its own board is turned.'],
 ['Motors',[['A digital signal to the motor controller (DShot)',[['On',1],['Off','The motor controller on this board understands the digital signal: it is quicker, and needs no calibrating.']]],
  ['Each motor reports its speed back',[['On',1],['Off','With the speed reports it can refuse to take off when a motor does not start, and filter out the motors\' shaking.']]],
  ['The motors idle slowly once it is armed',[['On',1],['Off','A slow idle shows everyone that the motors are live before it lifts off.']]]],
  'The motors get a digital signal, report their speed, and idle slowly when armed.'],
 ['Wiring',[['The 6-pin GPS socket: what is plugged into it?',[['This computer, the one with the camera',1],['A GPS','There is no GPS on this quad. Follow the four wires from the computer with the camera: they end in the 6-pin socket.'],['Nothing','Look again: the four wires from the computer with the camera end in the 6-pin socket.']]],
  ['The 4-pin socket?',[['The sensor underneath, for flow and height',1],['A radio receiver','There is no radio on this quad. Follow the cable from the sensor underneath.'],['Nothing','Look again: the cable from the sensor underneath ends in the 4-pin socket.']]],
  ['The flight controller\'s Bluetooth module',[['Switch it off',1],['Leave it on','Anyone in the room with a phone could connect to your quad. Switch it off.']]]],
  'It knows which socket carries what, and nobody else can connect to it.'],
 ['Position',[['Where should it get its position from?',[['The sensor that watches the floor',1],['Satellites (GPS)','Satellite signals hardly reach indoors, and this quad has no GPS.'],['A compass','Indoors, steel and cables bend a compass, and this quad has none.']]],
  ['And its height?',[['The laser in the same sensor',1],['Air pressure (the barometer)','Air pressure drifts when a door opens, and with the motors\' own wind. The laser measures the real distance to the floor.']]]],
  'Position from the floor sensor\'s camera, height from its laser. No GPS, no compass.'],
 ['Safety',[['If this computer stops talking to it',[['Land',1],['Keep hovering','Then nothing could steer it any more: landing is the safe answer.']]],
  ['If it loses track of where it is',[['Land',1],['Keep flying','Without its position it would drift into the net. It lands.']]],
  ['If a motor does not start',[['Do not take off',1],['Take off anyway','With one motor stopped it would flip over at once.']]]],
  'When something goes wrong, it comes down gently. Your phone is its only control: there is no radio.'],
 ['Style',[['How should it fly inside the net?',[['Gently: slowly, with small leans and a low ceiling',1],['Sport: fast and steep','In a small net a fast quad reaches the wall before anyone can react.']]]],
  'At most half a metre a second and 20 degrees of lean, and never above its ceiling.'],
 ['Tune',[['How big are your propellers?',[['3-inch, about 77 mm across',1],['5-inch','Measure one: about 77 mm across, which is 3 inches.'],['10-inch','Measure one: about 77 mm across, which is 3 inches.']]]],
  'Its filters and gains suit a small 3-inch quad, gentle for a first flight. It learns its own hover power as it flies.'],
 ['Battery',[['Which packs will it fly on?',[['2S or 3S: recognise each pack when it is plugged in',1],['2S only','The workshop has both kinds: let it recognise each pack, so that its low-battery levels fit.'],['3S only','The workshop has both kinds: let it recognise each pack, so that its low-battery levels fit.']]],
  ['When the battery runs low',[['Land',1],['Keep flying','An empty pack drops it out of the air: it lands while it still can.']]]],
  'It recognises a 2S or 3S pack at every start, and lands before the battery runs out.']];
const ICO={x:'<svg viewBox="0 0 40 40"><path d="M9 9 31 31M31 9 9 31" stroke="#fff" stroke-width="3.2" stroke-linecap="round"/><circle cx="9" cy="9" r="5" fill="none" stroke="#E7E43E" stroke-width="2"/><circle cx="31" cy="9" r="5" fill="none" stroke="#E7E43E" stroke-width="2"/><circle cx="9" cy="31" r="5" fill="none" stroke="#E7E43E" stroke-width="2"/><circle cx="31" cy="31" r="5" fill="none" stroke="#E7E43E" stroke-width="2"/></svg>',
 p:'<svg viewBox="0 0 40 40"><path d="M20 5V35M5 20H35" stroke="#fff" stroke-width="3.2" stroke-linecap="round"/><circle cx="20" cy="5" r="4.5" fill="none" stroke="#E7E43E" stroke-width="2"/><circle cx="20" cy="35" r="4.5" fill="none" stroke="#E7E43E" stroke-width="2"/><circle cx="5" cy="20" r="4.5" fill="none" stroke="#E7E43E" stroke-width="2"/><circle cx="35" cy="20" r="4.5" fill="none" stroke="#E7E43E" stroke-width="2"/></svg>',
 h:'<svg viewBox="0 0 40 40"><path d="M20 4V36M6 12 34 28M6 28 34 12" stroke="#fff" stroke-width="2.8" stroke-linecap="round"/><g fill="none" stroke="#E7E43E" stroke-width="2"><circle cx="20" cy="4" r="3.5"/><circle cx="20" cy="36" r="3.5"/><circle cx="6" cy="12" r="3.5"/><circle cx="34" cy="28" r="3.5"/><circle cx="6" cy="28" r="3.5"/><circle cx="34" cy="12" r="3.5"/></g></svg>'};
let ans={},tsel=-1,shownTask=-2;
const WORDS={FRAME_CLASS:'1 means a quadcopter',FRAME_TYPE:'1 is the X layout: front right, rear right, rear left, front left. 3 is the same layout built props out: every motor turns the other way',AHRS_ORIENTATION:'the board sits turned 45 degrees, its arrow at the front-right corner',
MOT_PWM_TYPE:'5 is DShot300, the digital signal to the motor controller',SERVO_BLH_BDMASK:'all four outputs report their motor speed back',MOT_SPIN_ARM:'how fast the motors idle once armed (7 %)',MOT_SPIN_MIN:'the slowest a motor may turn in flight',
SERIAL3_PROTOCOL:'the GPS socket speaks MAVLink 2, to this companion',SERIAL3_BAUD:'at 115200 baud',GPS1_TYPE:'no GPS fitted',SERIAL4_PROTOCOL:'the 4-pin socket: the flow and height sensor',SERIAL8_PROTOCOL:'the Bluetooth module, switched off',
FLOW_TYPE:'optical flow arrives over MAVLink (0: no flow sensor on this quad; it then flies without position hold)',FLOW_ORIENT_YAW:'the flow sensor sits half a turn round: wrong here and the quad runs away',RNGFND1_TYPE:'the height laser arrives over MAVLink (0: none on this quad)',RNGFND1_MAX:'it measures up to 6 m',
EK3_SRC1_VELXY:'speed over the floor from the flow sensor (0: from nothing, there is no sensor)',EK3_SRC1_POSZ:'height from the laser (1: from the barometer, there is no laser)',EK3_SRC1_YAW:'no compass',COMPASS_ENABLE:'compass off',EK3_FLOW_DELAY:'how late the flow readings arrive, in ms',
MAV_GCS_SYSID:'the heartbeat it watches is this companion\'s (240)',FS_GCS_ENABLE:'that heartbeat missing for 5 s: land',GUID_TIMEOUT:'no command for 1 s: stop and hold still',FS_EKF_ACTION:'position estimate lost: land',
TKOFF_RPM_MIN:'every motor must turn at 500 rpm or more before it may take off',FS_THR_ENABLE:'no radio failsafe: there is no radio',ARMING_SKIPCHK:'skip only the radio check',
WP_SPD:'fastest sideways: 0.5 m/s',ATC_ANGLE_MAX:'leans 20 degrees at most',FENCE_ENABLE:'a ceiling it keeps by itself',FENCE_ALT_MAX:'2.5 m above where it was armed',FENCE_ACTION:'above the ceiling: land',
INS_HNTCH_ENABLE:'a notch filter that follows the motor speed',INS_GYRO_FILTER:'gyro filter, 80 Hz',ATC_RAT_RLL_P:'roll gain: half the firmware\'s, for a gentle first flight',ATC_RAT_PIT_P:'pitch gain: the same',MOT_THST_HOVER:'first guess of the hover thrust; each quad learns its own',
SCR_ENABLE:'run the battery script on the SD card',BATT_FS_LOW_ACT:'battery low: land',BATT_FS_CRT_ACT:'battery critical: land',BATT_LOW_VOLT:'low-battery level (the script sets it for 2S or 3S)',LOG_BITMASK:'what goes into the flight log'};
const PRE=[[/MSCI: no battery/i,'The battery script sees no battery.'],[/MSCI/i,'The battery script does not accept this pack.'],[/Position Estimate/i,'No position estimate: the flow and height sensor must see the floor.'],[/inconsistent/i,'Its two sensors of one kind disagree. Let it stand still for a minute, or restart it.'],[/calibrat/i,'A calibration is missing: ask an instructor.'],[/log|SD card|card/i,'The SD card is missing or cannot be written.'],[/RC not/i,'The settings are not loaded: step 2.'],[/frame/i,'The frame is not set: step 2.'],[/fence/i,'It is outside its fence.'],[/battery/i,'The battery is too low or not recognised.']];
const CORN=['fr','rr','rl','fl'],CORNAME={fr:'front right',rr:'rear right',rl:'rear left',fl:'front left'},WANTCW={fr:0,rr:1,rl:0,fl:1};
let S=null,built=null,card=-1,noteT=0,pick={c:'',d:''},doneStep=-1,doneAt=0,prevCur=-2,cardDone=-1,cardDoneAt=0;
function note(t){const n=$('note');n.textContent=t;n.className='on';clearTimeout(noteT);noteT=setTimeout(()=>{n.className=''},5000)}
function cmd(q){return fetch('/suc?'+q+'&t='+Date.now(),{cache:'no-store'}).then(r=>r.json()).then(r=>{if(!r.ok&&r.why)note(r.why);setTimeout(poll,120);return r}).catch(()=>{note('No answer from the quad.');return{ok:0}})}
function esc(t){return String(t==null?'':t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
function set(id,v){const e=$(id);if(e&&e.textContent!==String(v))e.textContent=v}
function html(id,v){const e=$(id);if(e&&e.innerHTML!==v)e.innerHTML=v}
function show(id,on){const e=$(id);if(e)e.style.display=on?'':'none'}
function dis(id,off){const e=$(id);if(e)e.disabled=!!off}
const RN=['','PASS','FAIL','WARN'],RC=['','ok','bad','warn'];
function resBox(i){const r=S.res[i];if(!r||!r[0])return '';return '<div class="res '+RC[r[0]]+'"><b>'+(r[0]==1?'Done':r[0]==2?'Not right yet':'Done, with a warning')+'</b><span>'+esc(r[2])+'</span></div>'}
function plain(t){for(const p of PRE)if(p[0].test(t))return p[1];return t}
// ---- pictures
function quadSvg(id){let m='';const P={fr:[150,50],rr:[150,150],rl:[50,150],fl:[50,50]};
 for(const c of CORN){const [x,y]=P[c];m+='<g class="m" data-c="'+c+'" id="'+id+c+'"><circle class="d" cx="'+x+'" cy="'+y+'" r="29"/><path class="ar" fill="none" stroke="#E7E43E" stroke-width="3" stroke-linecap="round" d=""/><text x="'+x+'" y="'+y+'">'+c.toUpperCase()+'</text></g>'}
 return '<svg class="quad" id="'+id+'" viewBox="0 0 200 212"><path d="M62 62 138 138M138 62 62 138" stroke="rgba(255,255,255,.35)" stroke-width="9" stroke-linecap="round"/><rect x="78" y="76" width="44" height="48" rx="10" fill="#26383a" stroke="rgba(255,255,255,.4)" stroke-width="1.5"/><circle cx="100" cy="82" r="6" fill="#E7E43E"/><text x="100" y="8" style="font-size:11px;fill:#E7E43E;letter-spacing:.14em">FRONT · CAMERA</text>'+m+'<text x="100" y="204" style="font-size:10px;fill:#9db1af">seen from above</text></svg>'}
function arrowPath(c,cw){const P={fr:[150,50],rr:[150,150],rl:[50,150],fl:[50,50]};const [x,y]=P[c];const r=38,a0=-0.3,a1=Math.PI*1.25;
 const p=a=>[x+r*Math.cos(a),y+r*Math.sin(a)];const s=p(cw?a0:a1),e=p(cw?a1:a0);const sweep=cw?1:0;
 const tip=e,ang=(cw?a1:a0)+(cw?Math.PI/2:-Math.PI/2),h1=[tip[0]+9*Math.cos(ang+2.6),tip[1]+9*Math.sin(ang+2.6)],h2=[tip[0]+9*Math.cos(ang-2.6),tip[1]+9*Math.sin(ang-2.6)];
 return 'M'+s[0].toFixed(1)+' '+s[1].toFixed(1)+' A'+r+' '+r+' 0 1 '+sweep+' '+e[0].toFixed(1)+' '+e[1].toFixed(1)+' M'+h1[0].toFixed(1)+' '+h1[1].toFixed(1)+' L'+tip[0].toFixed(1)+' '+tip[1].toFixed(1)+' L'+h2[0].toFixed(1)+' '+h2[1].toFixed(1)}
function quadMark(id,lit,arrows,ok){for(const c of CORN){const g=$(id+c);if(!g)continue;g.classList.toggle('lit',c==lit);g.classList.toggle('pick',c==pick.c&&id=='qf');g.classList.toggle('ok',!!(ok&&ok[c]));
 const a=g.querySelector('.ar'),want=arrows&&arrows[c]!=null?arrows[c]:null;a.setAttribute('d',want==null?'':arrowPath(c,want));a.setAttribute('opacity',c==lit||!lit?'1':'.35')}}
function side(rot,front){// the quad from the side (camera end to the right) or from behind (front: true), turned by rot degrees, resting on a table
 const y=(rot%180==0)?13:-3;
 return '<svg viewBox="-40 -32 80 64"><path d="M-36 27H36" stroke="#9db1af" stroke-width="2.5" stroke-linecap="round"/><g transform="translate(0 '+y+') rotate('+rot+')"><rect x="-24" y="-5" width="48" height="10" rx="3" fill="#41595b" stroke="rgba(255,255,255,.75)"/><rect x="-28" y="-11" width="12" height="5" rx="2" fill="#cfdedc"/><rect x="16" y="-11" width="12" height="5" rx="2" fill="#cfdedc"/><path d="M-18 5v6M18 5v6" stroke="#cfdedc" stroke-width="2.5"/>'+(front?'<text x="-21" y="1" style="font:600 7px CP,sans-serif;fill:#E7E43E;text-anchor:middle;dominant-baseline:central">L</text><text x="21" y="1" style="font:600 7px CP,sans-serif;fill:#E7E43E;text-anchor:middle;dominant-baseline:central">R</text>':'<circle cx="24" cy="0" r="4.2" fill="#E7E43E"/>')+'</g></svg>'}
// what each position is called, its picture, and how to put the quad so
const POS=[['On its feet',side(0),'Stand it on its feet, the normal way up, and let go.'],
 ['Left side down',side(-90,1),'Lay it on its LEFT side: the left arms rest on the table, the right arms point up.'],
 ['Right side down',side(90,1),'Lay it on its RIGHT side: the right arms rest on the table.'],
 ['Nose down',side(90),'Stand it on its NOSE: the camera end on the table, the back pointing up.'],
 ['Nose up',side(-90),'Stand it on its TAIL: the camera end points up at the ceiling.'],
 ['On its back',side(180),'Turn it upside down, resting on its top.']];
function gauge(id){return '<svg class="gauge" id="'+id+'" viewBox="-60 -60 120 120"><defs><clipPath id="'+id+'c"><circle r="54"/></clipPath></defs><g clip-path="url(#'+id+'c)"><g id="'+id+'h"><rect x="-120" y="-120" width="240" height="120" fill="#1d5560"/><rect x="-120" y="0" width="240" height="120" fill="#4b5b2c"/><path d="M-120 0H120" stroke="#fff" stroke-width="1.2"/></g></g><circle r="54" fill="none" stroke="rgba(255,255,255,.35)" stroke-width="2"/><path d="M-26 0h16l6 6 6-6h16" stroke="#E7E43E" stroke-width="3" fill="none" stroke-linecap="round" stroke-linejoin="round"/><text id="'+id+'t" y="44" style="font:600 9px CP,sans-serif;fill:#fff;text-anchor:middle">-</text></svg>'}
function gaugeSet(id,roll,pitch){const h=$(id+'h');if(h)h.setAttribute('transform','rotate('+(-roll).toFixed(1)+') translate(0 '+(pitch*1.6).toFixed(1)+')');set(id+'t','roll '+(roll>0?'+':'')+roll.toFixed(0)+'°  pitch '+(pitch>0?'+':'')+pitch.toFixed(0)+'°')}
// ---- the steps: each builds its card once and updates it from every reading
const B=[],U=[];
function head(i,tag){return '<h2><i class="n">'+(i+1)+'</i><span>'+STEPS[i][1]+'</span><em class="tag" id="tg">'+(tag||'')+'</em></h2>'}
function tagSet(i){const r=S.res[i][0],run=S.cur==i,e=$('tg');if(!e)return;e.className='tag '+(run?'now':RC[r]);e.textContent=run?'NOW':(r?(r==1?'DONE':r==2?'NOT RIGHT':'WARNING'):'')}
function common(){return '<div class="msg" id="mg"></div><div class="err" id="er"></div>'}
function commonSet(i){const run=S.cur==i,m=$('mg');if(m){m.textContent=run||S.last==i?S.msg:'';m.className='msg'+(S.warn?'':' i')}set('er',S.err&&(run||S.last==i)?S.err:'');html('rs',resBox(i))}
B[0]=()=>head(0)+'<p class="why">The flight controller is your quad\'s brain. The small computer on top, which serves this page, talks to it through four wires. First: does it answer, and is it running the right software?</p><div class="live"><div><small>Firmware</small><b id="c_fw">-</b></div><div><small>Board</small><b id="c_bd">-</b></div><div><small>Its own number</small><b id="c_id">-</b></div></div><div class="msg" id="c_diag"></div>'+common()+'<div id="rs"></div><div class="row"><button class="btn" id="c_go">Check it</button></div>';
U[0]=s=>{const f=s.fc;set('c_fw',f.fw||'-');set('c_bd',f.board||'-');set('c_id',f.uid?'…'+f.uid.slice(-8):'-');
 let d='';if(!s.link){const w=s.wire;d=w.ubx>=0&&w.ubx<5000?'The flight controller\'s GPS socket is still set for a GPS. An instructor sets it for this companion once, over USB: SERIAL3_PROTOCOL 2, SERIAL3_BAUD 115.':(w.bytes==0?'Nothing comes down the wire at all. Is the battery in? Are the four wires on the flight controller\'s GPS socket, and pushed home?':(w.frames==0?'Something talks on the wire, but not MAVLink at 115200 baud: SERIAL3_BAUD must be 115.':'No answer from the flight controller lately. Is it powered?'))}
 set('c_diag',d);dis('c_go',s.cur>=0&&s.cur!=0);set('c_go',s.res[0][0]==2?'Check it again':'Check it')};
B[1]=()=>head(1)+'<p class="why">Eight decisions about your quad, from its shape to what it should do when something goes wrong. Look at your quad for the answers. Each one is sent to the flight controller, and it confirms it. At the end it saves everything and restarts.</p><div class="row"><button class="btn" id="s_go">Begin</button></div><div class="tchips" id="tchips">'+TASKS.map((t,k)=>'<button id="tc'+k+'">'+t[0]+'</button>').join('')+'</div><div class="task" id="task"></div><div class="row"><button class="btn" id="s_apply">Save and restart</button><span class="sub" id="s_left"></span></div><div class="meter" id="s_m" style="display:none"><u id="s_mu"></u></div><p class="ask y" id="s_st"></p>'+common()+'<div id="rs"></div>';
function taskBuild(k){const T=TASKS[k];card=k;
 $('task').innerHTML='<h3><span>'+(k+1)+' of 8 · '+T[0]+'</span><em class="tag ok" id="t_ok"></em></h3>'+T[1].map((row,r)=>'<div class="q">'+esc(row[0])+'</div><div class="opts">'+row[1].map((o,i)=>'<button id="o'+k+'_'+r+'_'+i+'">'+(o[2]?ICO[o[2]]:'')+'<span>'+esc(o[0])+'</span></button>').join('')+'</div><div class="msg" id="h'+k+'_'+r+'"></div>').join('')+
 '<div class="row"><button class="btn" id="t_send">Send to the flight controller</button></div><div class="res ok" id="t_done" style="display:none"><b>Sent, and confirmed by the flight controller</b><span>'+esc(T[2])+'</span></div><div class="row"><button class="btn g" id="t_next">Next</button></div><details id="t_det"><summary>What it set inside</summary><div class="lines" id="t_lines"></div></details>';
 T[1].forEach((row,r)=>row[1].forEach((o,i)=>{$('o'+k+'_'+r+'_'+i).onclick=()=>{if(S&&S.set&&((S.set.done>>k)&1)&&S.cur==1)return;ans[k+'.'+r]=o[1]===1?i:'w'+i;$('h'+k+'_'+r).textContent=o[1]===1?'':o[1];U[1](S)}}));
 $('t_send').onclick=()=>{$('t_send').disabled=true;cmd('a=write&c='+k)};shownTask=k}
// The eight decisions go in order, like the steps: the first one not yet confirmed is the one shown.
// Once the flight controller confirms it, it stays a moment, then the next one opens by itself.
U[1]=s=>{const run=s.cur==1,ready=run&&s.ph==1,st=s.set,done=run?(st.done||0):(s.res[1][0]==1?255:0);
 let first=7;for(let j=0;j<8;j++)if(!((done>>j)&1)){first=j;break}
 if(run&&shownTask>=0&&((done>>shownTask)&1)&&cardDone!==shownTask){cardDone=shownTask;cardDoneAt=Date.now()}
 const t=(cardDone>=0&&((done>>cardDone)&1)&&Date.now()-cardDoneAt<2500)?cardDone:first;
 for(let k=0;k<8;k++){const c=$('tc'+k);c.className=((done>>k)&1?'ok':'')+(k==t?' now':'');c.disabled=true}
 if(shownTask!==t)taskBuild(t);
 const T=TASKS[t],isdone=!!((done>>t)&1);let allRight=true;
 T[1].forEach((row,r)=>{const a=ans[t+'.'+r];row[1].forEach((o,i)=>{const b=$('o'+t+'_'+r+'_'+i);b.className=isdone&&o[1]===1?'right':(a===i?'right':(a==='w'+i?'wrong':''))});if(!isdone&&a!==row[1].findIndex(o=>o[1]===1))allRight=false});
 const busy=run&&s.ph!=1,writing=run&&s.ph==2&&st.card==t;
 show('t_send',!isdone);dis('t_send',!ready||!allRight);set('t_send',writing?'Sending...':'Send to the flight controller');
 show('t_done',isdone);show('t_next',false);set('t_ok',isdone?'✓':'');if(isdone)T[1].forEach((row,r)=>set('h'+t+'_'+r,''));
 if(st.card==t)html('t_lines',st.items.map(it=>'<span>'+esc(it[0])+'</span><span>'+fmt(it[1])+'</span><span class="st s'+(it[3]==2?4:it[3])+'" title="'+(it[3]==3?'after the restart':'')+'">'+(it[3]==3?'…':(it[3]==5?'✗':'✓'))+'</span>'+(WORDS[it[0]]?'<div class="w">'+esc(WORDS[it[0]])+'</div>':'')).join(''));
 show('t_det',isdone);
 show('s_go',!run);dis('s_go',s.cur>=0&&!run);set('s_go',s.res[1][0]==2?'Try again':'Begin');
 show('s_apply',run&&done==255);dis('s_apply',!ready);set('s_left',run&&done==255&&ready?'It restarts twice: keep the battery in.':'');
 show('s_m',busy&&s.ph!=2);if(busy){const j=st.job;$('s_mu').style.width=(j[1]?100*j[0]/j[1]:0)+'%'}
 set('s_st',busy&&s.ph!=2?(['Getting the flight controller ready...','','','Saving: restarting the flight controller...','Checking every setting after the restart...','Finishing what only exists after the restart...','Restarting it once more...','Checking every setting...'][s.ph]||''):'')};
function fmt(v){return (Math.round(v*10000)/10000).toString()}
B[2]=()=>head(2)+'<p class="why">The flight controller must know how it sits in the frame. If it thought the nose went up when it goes down, it would steer the wrong way and flip. You tip the quad, and it must agree. The front is the camera end.</p><div class="duo">'+gauge('g2')+'<div><p class="ask" id="t_ask"></p><p class="sub" id="t_seen"></p></div></div>'+common()+'<div id="rs"></div><div class="row"><button class="btn" id="t_go">Start</button><button class="btn q" id="t_x">Stop this step</button></div>';
U[2]=s=>{const run=s.cur==2,t=s.tilt||{r:0,p:0};gaugeSet('g2',t.r||0,t.p||0);const a=['Press Start, then pick the quad up.','Hold it level in your hands, still.','Tip the NOSE (camera end) DOWN, about 30 degrees, and hold it there.','Back to level, and hold it still.','Now roll it to its RIGHT: right side down, about 30 degrees.'];
 set('t_ask',run?a[s.ph]:'');$('t_ask').className='ask'+(run&&(s.ph==2||s.ph==4)?' y':'');
 set('t_seen',run&&(s.ph==2||s.ph==4)?('Since level: roll '+t.dr.toFixed(0)+'°, pitch '+t.dp.toFixed(0)+'°'):'');
 show('t_go',!run);dis('t_go',s.cur>=0);show('t_x',run)};
B[3]=()=>{let p='';for(let k=1;k<=6;k++)p+='<div id="ap'+k+'"><i>'+k+'</i>'+POS[k-1][1]+'<span>'+POS[k-1][0]+'</span></div>';
 return head(3)+'<p class="why">The flight controller has a sensor that feels gravity, like a spirit level. It learns its own small errors by feeling gravity from all six sides. You lay the quad on each side in turn: the big picture shows which, and the page checks that the quad really lies that way, and is still.</p>'+
 '<div class="bigpos"><div id="a_pic">'+POS[0][1]+'</div><div><p class="sub" id="a_n">Position 1 of 6</p><p class="ask y" id="a_ask">Press Start.</p><p class="sub" id="a_how"></p></div></div>'+
 '<div class="row"><button class="btn" id="a_go">Start</button><button class="btn g big2" id="a_take">Take this position</button></div>'+
 '<div class="live"><div><small>The quad is now</small><b id="a_is">-</b></div><div><small>Still</small><b id="a_st">-</b></div><div><small>Sides done</small><b id="a_bf">-</b></div></div>'+
 '<p class="sub">The order, one after another:</p><div class="pos">'+p+'</div>'+common()+'<div id="rs"></div><div class="row"><button class="btn q" id="a_x">Stop this step</button></div>'};
U[3]=s=>{const run=s.cur==3,a=s.acal||{pos:0,asked:0,taken:0,pose:[],match:0,still:0,is:'',before:[0,0,0,1,1,1]};
 const k=(run&&a.pos>=1&&a.pos<=6)?a.pos:1,asking=run&&s.ph==3;
 for(let j=1;j<=6;j++){const e=$('ap'+j);e.className=(run&&a.pos==j&&(s.ph==3||s.ph==4))?'now':((a.taken>>j)&1?'done':'')}
 html('a_pic',POS[k-1][1]);set('a_n','Position '+k+' of 6: '+POS[k-1][0].toLowerCase());
 const ask=!run?'Press Start, then lay the quad as the picture shows.':(s.ph==0?'Starting...':s.ph==3?(a.match?(a.still?'Good: press Take this position.':'Now let go, or hold it very still.'):POS[k-1][2]):s.ph==4?'Measuring... keep it still.':'');
 set('a_ask',ask);set('a_how',asking&&!a.match?'The Take button lights up when the quad lies this way and is still.':'');
 set('a_is',a.is?(a.is+(a.match?' ✓':'')):'-');set('a_st',a.pose&&a.pose[5]>=8?(a.still?'yes ✓':'no: hands off'):'-');
 let nd=0;for(let j=1;j<=6;j++)if((a.taken>>j)&1)nd++;set('a_bf',run||nd?nd+' of 6':'-');
 show('a_go',!run);dis('a_go',s.cur>=0);show('a_take',run&&(s.ph==3||s.ph==4));dis('a_take',!(asking&&a.match&&a.still));show('a_x',run)};
B[4]=()=>head(4)+'<p class="why">If the flight controller sits even a few degrees off square in the frame, the quad leans and drifts in every flight. It stands on the table twice, turned half round in between: a sloping table then cancels itself out, and what is left is the board\'s own tilt. More than 4 degrees and the board needs re-seating.</p><div class="duo">'+gauge('g4')+'<div><p class="ask" id="l_ask"></p><div class="live" style="grid-template-columns:1fr 1fr"><div><small>Board, nose up</small><b id="l_bp">-</b></div><div><small>Board, right down</small><b id="l_br">-</b></div><div><small>Table slope</small><b id="l_t">-</b></div><div><small>Turned</small><b id="l_t0">-</b></div></div></div></div>'+common()+'<div id="rs"></div><div class="row"><button class="btn" id="l_go">Start</button><button class="btn g" id="l_acc">Carry on anyway</button><button class="btn q" id="l_x">Stop this step</button></div>';
U[4]=s=>{const run=s.cur==4,l=s.level||{b:[0,0],t:[0,0],att:[0,0],trim0:[0,0],m1:[0,0],m2:[0,0]};gaugeSet('g4',l.att[1]||0,l.att[0]||0);
 const a=['Reading...','Stand the quad on its feet on a table, hands off, then press the button.','Measuring... keep your hands off.','Now turn it half round on the same spot, camera the other way, hands off.','Measuring again...','The board is somewhat off square. Re-seat it and measure again, or carry on.','Done.'];
 set('l_ask',run?(a[s.ph]||'')+(s.ph==3?' (turned '+Math.abs(l.turn||0).toFixed(0)+'°)':''):'');const done=l.m2[0]||l.m2[1];
 set('l_bp',done?(l.b[0]>0?'+':'')+l.b[0].toFixed(1)+'°':'-');set('l_br',done?(l.b[1]>0?'+':'')+l.b[1].toFixed(1)+'°':'-');set('l_t',done?Math.max(Math.abs(l.t[0]),Math.abs(l.t[1])).toFixed(1)+'°':'-');
 set('l_t0',run&&s.ph>=3?Math.abs(l.turn||0).toFixed(0)+'°':'-');
 const go=!run||s.ph==1||s.ph==3||s.ph==5;show('l_go',go);dis('l_go',!run&&s.cur>=0);set('l_go',!run?'Start':(s.ph==1?'It is standing':s.ph==3?'Turned':'Measure again'));show('l_acc',run&&s.ph==5);show('l_x',run)};
B[5]=()=>head(5)+'<p class="why">Three short checks of the sensor under the quad: the laser that measures height, the camera that watches the floor go by, and the two together standing where it will take off.</p>'+
 '<div class="cd"><h3><span>1 · Height</span><em class="tag" id="s0t"></em></h3><p>Lift the quad slowly to about knee height, then set it down again.</p><div class="row"><div class="big" id="s_rng">-<i>cm</i></div><div style="flex:1"><div class="meter"><u id="s_rm"></u></div></div></div><p class="sub" id="s0w"></p><div class="row"><button class="btn sm" id="s0b">Start</button></div></div>'+
 '<div class="cd"><h3><span>2 · Flow</span><em class="tag" id="s1t"></em></h3><p>Hold it level at chest height over a patterned floor in good light. Roll it left and right about ten times, then tip the nose up and down ten times. The flow camera must see the same movement as the gyro.</p><div class="bars" style="grid-template-columns:1fr 1fr 1fr"><div><small>Rolls</small><b id="s_fr">0</b><i><u id="s_frb"></u></i></div><div><small>Nose up, down</small><b id="s_fp">0</b><i><u id="s_fpb"></u></i></div><div><small>Picture quality</small><b id="s_fq">-</b><i><u id="s_fqb"></u></i></div></div><p class="sub" id="s1w"></p><div class="row"><button class="btn sm" id="s1b">Start</button></div></div>'+
 '<div class="cd"><h3><span>3 · On the floor</span><em class="tag" id="s2t"></em></h3><p>Stand it on the floor where it will take off and take your hands off. Six seconds.</p><div class="meter"><u id="s_flm"></u></div><p class="sub" id="s2w"></p><div class="row"><button class="btn sm" id="s2b">Start</button></div></div>'+common()+'<div id="rs"></div><div class="row"><button class="btn" id="s_go">Start</button><button class="btn q" id="s_x">Stop this step</button></div>';
U[5]=s=>{const run=s.cur==5,e=s.sens||{sub:0,ok:[0,0,0],why:['','',''],rng:0,flow:[0,0,0,0,0,0],fq:0,rage:-1};
 let nxp=0;while(nxp<3&&e.ok[nxp]==1)nxp++;   // the three parts go in order: only the next one has a button
 for(let k=0;k<3;k++){const t=$('s'+k+'t'),r=e.ok[k];t.className='tag '+(run&&e.sub==k&&s.ph==1||(k==2&&run&&e.sub==2&&s.ph==3)?'now':RC[r]);t.textContent=run&&e.sub==k&&(s.ph==1||s.ph==3)?'NOW':(r?(r==1?'✓':'✗'):'');set('s'+k+'w',e.why[k]||'');
  const b=$('s'+k+'b');show('s'+k+'b',run&&(s.ph==0||s.ph==2)&&k==nxp);b.textContent=r==2?'Try again':'Start'}
 const fresh=e.rage>=0&&e.rage<1500;html('s_rng',(fresh?e.rng:'-')+'<i>cm</i>');$('s_rm').style.width=Math.min(100,fresh?e.rng:0)+'%';
 set('s_fr',e.flow[0]);set('s_fp',e.flow[1]);$('s_frb').style.width=Math.min(100,e.flow[0]*2.5)+'%';$('s_fpb').style.width=Math.min(100,e.flow[1]*2.5)+'%';
 set('s_fq',e.fage>=0&&e.fage<1500?e.fq:'-');$('s_fqb').style.width=Math.min(100,(e.fq||0)/2.55)+'%';
 $('s_flm').style.width=(run&&e.sub==2&&s.ph==3?Math.min(100,s.phage/60):0)+'%';
 show('s_go',!run);dis('s_go',s.cur>=0);show('s_x',run)};
B[6]=()=>head(6)+'<p class="why">The quad flies on 2S or 3S packs. A script on the flight controller\'s SD card recognises the pack and sets the low-battery levels to match. Here you see that it did. Propellers stay off.</p><div class="live"><div><small>Pack</small><b id="b_v">-</b></div><div><small>By its voltage</small><b id="b_w">-</b></div><div><small>Script\'s levels</small><b id="b_c">-</b></div></div><div id="b_meter" style="display:none"><p class="sub">If you have a meter, measure across the pack and type what it reads. No meter? Press Done.</p><div class="row"><input class="num" id="b_in" inputmode="decimal" placeholder="7.92"><button class="btn q sm" id="b_chk">Compare</button></div></div>'+common()+'<div id="rs"></div><div class="row"><button class="btn" id="b_go">Start</button><button class="btn g" id="b_done">Done</button><button class="btn q" id="b_x">Stop this step</button></div>';
U[6]=s=>{const run=s.cur==6,b=s.batt||{cells:0,want:0};set('b_v',s.volt>0.5?s.volt.toFixed(2)+' V':'no pack');set('b_w',b.want?b.want+'S':'-');set('b_c',b.cells?b.cells+'S':'-');
 show('b_meter',run&&s.ph==3);show('b_go',!run);dis('b_go',s.cur>=0);show('b_done',run&&s.ph==3);show('b_x',run)};
B[7]=()=>head(7)+'<p class="why">Whoever soldered a motor decided, without knowing it, which way it turns: swap any two of its three wires and it turns the other way. Each motor now turns on its own, slowly, for two seconds. Then you pick the quad up and tip it toward the motor that turned: the quad feels which corner went down. And you say which way it turned. The page then puts order and direction right in the flight controller, with no resoldering, and proves it in ArduPilot\'s own order, the same way. Last, back on the table, each motor starts three times by itself.</p>'+
 '<div class="safe" id="m_safe"><b>Propellers off. Battery in. Fingers and cables away from the motors.</b><label class="chk"><input type="checkbox" id="m_props"> All four propellers are off</label><span class="sub">Each spin with the quad standing on the table. A small flag of tape on each motor\'s bell makes the direction easy to see.</span></div>'+
 '<p class="sub" id="m_out" style="display:none">This quad is built props out. Seen from above, front right and rear left turn clockwise, rear right and front left anticlockwise. Its propellers go on the opposite corners from the guide\'s picture.</p>'+
 '<div class="duo">'+quadSvg('qf')+'<div><p class="ask" id="m_ask"></p><p class="sub" id="m_tip"></p><p class="sub" id="m_ev"></p></div></div>'+
 '<div class="turn" id="m_turn"><button id="m_cw"><svg viewBox="0 0 24 24"><path d="M20 12a8 8 0 1 1-2.3-5.7M20 4v5h-5"/></svg>Clockwise</button><button id="m_ccw"><svg viewBox="0 0 24 24"><path d="M4 12a8 8 0 1 0 2.3-5.7M4 4v5h5"/></svg>Anticlockwise</button></div>'+
 '<div class="row"><button class="btn" id="m_go">Start</button><button class="btn" id="m_spin">Spin</button><button class="btn g" id="m_send">That is it</button><button class="btn q" id="m_none">Nothing turned</button><button class="btn q" id="m_unsure">Could not tell</button><button class="btn q sm" id="m_fast">Faster</button></div>'+
 '<div class="bars" id="m_bars"></div>'+common()+'<div id="rs"></div><div class="row"><button class="btn q" id="m_x">Stop this step</button></div>';
U[7]=s=>{const run=s.cur==7,m=s.mot||{fn:[33,34,35,36],peak:[0,0,0,0],rpm:[0,0,0,0],started:[0,0,0,0],tried:[0,0,0,0],chk:[0,0,0,0],o:0,k:0,props:0,pct:8,tip:[0,0,-1,-1],settle:0},ph=s.ph;
 const tip=m.tip||[0,0,-1,-1],answering=run&&(ph==5||ph==13),tc=tip[2],now=tip[3];
 if(!answering&&pick.d)pick={c:'',d:''};
 $('m_props').checked=!!m.props;show('m_safe',run);show('m_out',!!m.out);
 const check=run&&(ph==11||ph==12||ph==13),start=run&&(ph==14||ph==15);
 let ask='',lit='',arrows=null,ok={};
 if(!run)ask='';else if(ph<=2||ph==20)ask=m.props?'Reading the motor settings...':'Take all four propellers off and tick the box.';
 else if(ph==3)ask='Output '+(m.o+1)+' of 4: stand the quad on the table and press Spin. Watch which motor turns, and which way.';
 else if(ph==4)ask='Output '+(m.o+1)+' is turning: watch it.';
 else if(ph==11)ask='Proof, motor '+(m.k+1)+' of 4 in ArduPilot\'s order: stand it on the table and press Spin. Watch which motor turns, and which way.';
 else if(ph==12)ask='Motor '+(m.k+1)+' of 4 is turning: watch it.';
 else if(answering)ask=tc<0?'Now pick the quad up and tip it toward the motor that turned, so that that corner goes down. Hold it there.':'Got it. Which way did it turn, seen from above?';
 else if(ph==6||ph==7||ph==8)ask='Putting order and direction right in the flight controller, then restarting...';
 else if(start)ask=m.settle?'Put the quad back on the table, standing level, and let go. Then each motor starts three times by itself, slowly, to see that it starts every time.':'Each motor starts three times by itself, slowly, to see that it starts every time. Hands off.';
 else ask='Checking the motors...';
 if(answering){lit=tc>=0?CORN[tc]:(now>=0?CORN[now]:'');if(tc>=0&&pick.d)arrows={[CORN[tc]]:pick.d=='cw'?1:0}}
 if(check||start||(!run&&s.last==7&&s.res[7][0]==1)){for(let k=0;k<4;k++)if(m.chk[k])ok[CORN[k]]=1}
 quadMark('qf',lit,arrows,ok);set('m_ask',ask);$('m_ask').className='ask'+(answering?' y':'');
 set('m_tip',answering?(tc>=0?'Tipped toward the '+CORNAME[CORN[tc]]+' motor ✓':(now>=0?'Tipping toward the '+CORNAME[CORN[now]]+'... hold it':'Tipped: '+(tip[0]>0?'right ':'left ')+Math.abs(tip[0]).toFixed(0)+'°, nose '+(tip[1]<0?'down ':'up ')+Math.abs(tip[1]).toFixed(0)+'°: tip it toward a corner')):'');
 let ev='';if(answering){const t=m.peak.map((r,i)=>r>300?'output '+(i+1)+' '+r+' rpm':'').filter(x=>x);ev=t.length?('The motor controller says: '+t.join(', ')+'.'):'The motor controller reported no motor turning.'}
 if(run)ev+=(ev?' ':'')+'Speed '+m.pct+' %.';set('m_ev',ev);
 show('m_turn',answering&&tc>=0);$('m_cw').className=pick.d=='cw'?'pick':'';$('m_ccw').className=pick.d=='ccw'?'pick':'';
 html('m_bars',(start||check||(s.last==7&&!run&&s.res[7][0]))?[0,1,2,3].map(k=>'<div><small>'+CORNAME[CORN[k]]+'</small><b>'+(m.chk[k]||'-')+'</b><i><u style="width:'+Math.min(100,(m.chk[k]||0)/Math.max(1,Math.max(...m.chk))*100)+'%"></u></i><small style="margin-top:6px">'+(m.tried[k]?m.started[k]+' of '+m.tried[k]+' starts':'')+'</small></div>').join(''):'');
 show('m_go',!run);dis('m_go',s.cur>=0);show('m_spin',run&&(ph==3||ph==4||ph==11||ph==12));dis('m_spin',!m.props||ph==4||ph==12);set('m_spin',ph==4||ph==12?'Turning...':'Spin');
 show('m_none',run&&ph==5);show('m_unsure',answering);show('m_send',answering);dis('m_send',!(tc>=0&&pick.d));show('m_fast',run&&(ph==3||ph==11));dis('m_fast',m.pct>=12);show('m_x',run);
 $('stopbar').className=run&&m.props?'on':''};
B[8]=()=>head(8)+'<p class="why">The checks to run before every take-off. Each motor starts by itself, one after another, and the motor controller reports how fast it turns: every motor must start, and none may be much slower than the others. Then the battery, and the flight controller\'s own pre-arm checks. The propellers stay off. Stand the quad on the floor where it will take off.</p>'+
 '<div class="safe" id="f_safe"><b>Propellers off. Battery in. Fingers and cables away from the motors.</b><label class="chk"><input type="checkbox" id="f_props"> All four propellers are off</label></div>'+
 '<div class="list" id="f_items"></div><div class="bars" id="f_bars"></div>'+common()+'<div id="rs"></div>'+
 '<div class="row"><button class="btn" id="f_go">Start</button><button class="btn g" id="f_run">Run the checks</button><button class="btn q" id="f_x">Stop this step</button></div>';
const FIN=['Each motor starts and turns','The battery','The flight controller\'s own pre-arm checks','It knows where it is'];
U[8]=s=>{const run=s.cur==8,ph=s.ph,f=s.fin||{items:[],rpm:[0,0,0,0],spun:[0,0,0,0],props:0,k:0,read:0};
 const shown=run||s.last==8,its=f.items||[];
 $('f_props').checked=!!f.props;show('f_safe',run);
 const busy=[run&&(ph==2||ph==3),run&&ph==1,run&&(ph==5||ph==6),run&&(ph==5||ph==6)];
 html('f_items',shown?FIN.map((n,i)=>{const it=its[i]||[0,''],st=it[0];
  let d=it[1]?(i==2&&st==2?plain(it[1])+' ('+it[1]+')':it[1]):(busy[i]?'checking...':'');
  return '<div class="'+RC[st]+'"><i>'+(st==1?'✓':(st==2||st==3)?'!':(busy[i]?'…':i+1))+'</i><p><b>'+n+'</b><span>'+esc(d)+'</span></p></div>'}).join(''):'');
 const spun=f.spun||[0,0,0,0],rpm=f.rpm||[0,0,0,0],top=Math.max(1,...rpm),going=run&&ph>=2&&ph<=4;
 html('f_bars',going||(shown&&spun.some(x=>x))?[0,1,2,3].map(k=>{const now=run&&ph==3&&f.k==k;
  return '<div><small>'+CORNAME[CORN[k]]+'</small><b>'+(spun[k]?rpm[k]:(now?'…':'-'))+'</b><i><u style="width:'+(spun[k]?Math.min(100,rpm[k]/top*100):0)+'%"></u></i><small style="margin-top:6px">'+(spun[k]?'rpm at idle':(now?'turning':''))+'</small></div>'}).join(''):'');
 show('f_go',!run);dis('f_go',s.cur>=0);set('f_go',s.res[8][0]==2?'Try again':'Start');
 show('f_run',run&&ph==0);dis('f_run',!f.props||!f.read);show('f_x',run);
 $('stopbar').className=run&&f.props&&ph>=1&&ph<=4?'on':''};
// ---- all nine done
B[9]=()=>'<h2><i class="n">✓</i><span>Your quad is set up</span><em class="tag ok" id="tg">DONE</em></h2><p class="why">All nine steps passed, one after another. Next, with an instructor: the propellers go on, each in its own corner, and then its first hover in the net, with you beside it.</p><div class="list" id="d_list"></div><div class="row"><button class="btn q" id="d_again">Run the pre-arm checks again</button></div><p class="sub">Before a later flight, or after a knock or a repair, run the pre-arm checks again. The propellers come off for it.</p>';
U[9]=s=>{html('d_list',s.res.map((r,i)=>'<div class="'+RC[r[0]]+'"><i>'+(r[0]==1?'✓':'!')+'</i><p><b>'+(i+1)+'. '+STEPS[i][1]+'</b><span>'+esc(r[2])+'</span></p></div>').join(''));dis('d_again',s.cur>=0)};
// ---- what the buttons do
function wire(i){
 const on=(id,f)=>{const e=$(id);if(e)e.onclick=f};
 if(i==0)on('c_go',()=>cmd('a=start&s=0'));
 if(i==1){on('s_go',()=>{ans={};tsel=-1;shownTask=-2;cardDone=-1;cmd('a=start&s=1')});on('s_apply',()=>cmd('a=apply'))}
 if(i==2){on('t_go',()=>cmd('a=start&s=2').then(r=>{if(r.ok)cmd('a=go')}));on('t_x',()=>cmd('a=cancel'))}
 if(i==3){on('a_go',()=>cmd('a=start&s=3'));on('a_take',()=>cmd('a=take'));on('a_x',()=>cmd('a=cancel'))}
 if(i==4){on('l_go',()=>{if(S.cur==4)cmd('a=go');else cmd('a=start&s=4')});on('l_acc',()=>cmd('a=accept'));on('l_x',()=>cmd('a=cancel'))}
 if(i==5){on('s_go',()=>cmd('a=start&s=5'));on('s_x',()=>cmd('a=cancel'));for(let k=0;k<3;k++)on('s'+k+'b',()=>cmd('a=redo&n='+k))}
 if(i==6){on('b_go',()=>cmd('a=start&s=6'));on('b_done',()=>cmd('a=go'));on('b_x',()=>cmd('a=cancel'));on('b_chk',()=>{const v=parseFloat(($('b_in').value||'').replace(',','.'));if(v>0)cmd('a=meter&v='+v);else note('Type the meter\'s reading, for example 7.92')})}
 if(i==7){on('m_go',()=>cmd('a=start&s=7'));$('m_props').onchange=e=>cmd('a=props&ok='+(e.target.checked?1:0));on('m_spin',()=>{pick={c:'',d:''};cmd('a=spin')});
  on('m_cw',()=>{pick.d='cw';U[7](S)});on('m_ccw',()=>{pick.d='ccw';U[7](S)});
  on('m_send',()=>{cmd((S.ph==13?'a=check':'a=answer')+'&d='+pick.d);pick={c:'',d:''}});
  on('m_none',()=>{cmd('a=answer&c=none&d=none');pick={c:'',d:''}});on('m_unsure',()=>{cmd((S.ph==13?'a=check':'a=answer')+'&d=unsure');pick={c:'',d:''}});
  on('m_fast',()=>cmd('a=faster'));on('m_x',()=>cmd('a=cancel'))}
 if(i==8){on('f_go',()=>cmd('a=start&s=8'));$('f_props').onchange=e=>cmd('a=props&ok='+(e.target.checked?1:0));on('f_run',()=>cmd('a=go'));on('f_x',()=>cmd('a=cancel'))}
 if(i==9)on('d_again',()=>cmd('a=start&s=8'))}
$('stopb').onclick=()=>cmd('a=stop').then(()=>note('Motors stopped.'));
// ---- the frame
// The steps go in order, and the page goes with them: it shows the step under way, or else the next
// one to do. A step that has just passed stays a moment with its result, then the next one opens by
// itself. The bar along the top and the list of results only show where the set-up stands: nothing
// in them opens another step.
function nextStep(s){if(s.next!=null)return s.next;for(let i=0;i<9;i++)if(s.res[i][0]!=1&&s.res[i][0]!=3)return i;return 9}
function progress(s,showing){const nx=nextStep(s);let h='';for(let i=0;i<9;i++){const r=s.res[i][0],c=(s.cur==i||(s.cur<0&&i==nx&&showing==nx))?'now':RC[r]||'';h+='<li class="'+c+(showing==i?' open':'')+'"><i>'+(r==1&&s.cur!=i?'✓':r==2&&s.cur!=i?'!':i+1)+'</i><b>'+STEPS[i][0]+'</b></li>'}
 html('prog',h)}
function listAll(s){html('list',s.res.map((r,i)=>'<div class="'+RC[r[0]]+'"><i>'+(r[0]==1?'✓':r[0]==2?'!':r[0]==3?'!':i+1)+'</i><p><b>'+(i+1)+'. '+STEPS[i][1]+'</b><span>'+(r[0]?esc(r[2]):'not done yet')+'</span></p></div>').join(''))}
function render(){if(!S)return;const nx=nextStep(S);let i;
 if(S.cur>=0){i=S.cur;doneStep=-1}
 else if(doneStep>=0&&Date.now()-doneAt<(S.res[doneStep][0]==3?7000:3000))i=doneStep;
 else{doneStep=-1;i=nx>=9?9:nx}
 if(built!==i){built=i;$('stage').innerHTML=B[i]();wire(i);if(i!=7&&i!=8)$('stopbar').className=''}
 progress(S,i);U[i](S);if(i<9){tagSet(i);commonSet(i)}
 let nl=$('nextline');if(!nl){nl=document.createElement('div');nl.id='nextline'}if(nl.parentNode!==$('stage'))$('stage').appendChild(nl);
 if(i===doneStep){   // just passed: its result, and nothing to press; the next step opens by itself
  $('stage').querySelectorAll('button,.chk').forEach(b=>{b.style.display='none'});
  nl.className='res ok';nl.innerHTML='<b>'+(nx>=9?'All nine steps done':'Next: step '+(nx+1)+', '+esc(STEPS[nx][1]))+'</b><span>It opens by itself in a moment.</span>'}
 else if(S.cur<0&&i<9&&S.last>i&&S.last<9&&S.res[S.last][0]==2){   // a later step traced its failure to this one
  nl.className='res bad';nl.innerHTML='<b>Step '+(S.last+1)+' sent the set-up back to this step</b><span>'+esc(S.res[S.last][2])+'. Do this step again; the steps after it follow, in order.</span>'}
 else{nl.className='';nl.innerHTML=''}}
// The sensor switch (an instructor's decision): whether this quad flies with the flow sensor under it, or with none
// and no position hold. Two taps, because it restarts the flight controller and changes how the quad flies.
let senAsk=false,senT=null;
function senShow(s){const e=s.sen||{bare:-1,ph:0,res:0,msg:''},b=e.bare,bt=$('sen_b');
 set('sen_s',e.ph?'telling the flight controller':(b<0?'-':(b?'none on this quad':'fitted')));
 set('sen_p',b==1?'With an instructor. This quad is set up with no flow sensor: it flies without position hold, it slides, and the person at the phone holds it in place by hand. When a sensor has been plugged in under it, say so here. The flight controller restarts, and step 6 then checks the sensor before the quad flies with it.'
  :'With an instructor. This quad is set up for the flow sensor under it. If it is to fly with no sensor fitted, say so here. The flight controller restarts, and from then on nothing holds the quad in place: it slides, and the person at the phone holds it by hand. Code is not flown on such a quad.');
 bt.textContent=senAsk?'Tap again: the flight controller restarts':(b==1?'A sensor is fitted now':'Fly without the sensor');
 bt.disabled=b<0||e.ph>0||s.cur>=0||!s.link||!!s.armed;bt.className='btn sm '+(senAsk?'red':'q');
 set('sen_m',e.ph?'Writing four settings, restarting, reading them back: about ten seconds.':(e.res==2?'It did not work: '+e.msg+'.':(e.res==1?'Done: '+e.msg+'.':'')))}
$('sen_b').onclick=()=>{if(!senAsk){senAsk=true;clearTimeout(senT);senT=setTimeout(()=>{senAsk=false},4000);if(S)senShow(S);return}
 senAsk=false;clearTimeout(senT);cmd('a=sensor&on='+(S&&S.sen&&S.sen.bare==1?1:0))};
function showAll(s){S=s;senShow(s);set('qname',s.id||'HF150');$('dot').style.background=s.link?'#69E77F':'#E7E43E';
 set('pill',!s.link?'No flight controller':(s.armed?'Motors on':(s.cur>=0?'Step '+(s.cur+1):(nextStep(s)>=9?'Set up':'Standing by'))));
 if(prevCur>=0&&s.cur<0&&s.last===prevCur&&s.res[prevCur]&&(s.res[prevCur][0]==1||s.res[prevCur][0]==3)){doneStep=prevCur;doneAt=Date.now()}
 prevCur=s.cur;
 render();listAll(s);set('log',(s.texts||[]).map(t=>t[2]).join('\n'))}

function poll(){fetch('/su?c='+card,{cache:'no-store'}).then(r=>r.json()).then(showAll).catch(()=>{set('pill','No answer from the quad');$('dot').style.background='#ff8f8f'})}
setInterval(poll,450);poll();
</script></body></html>
)SETUP";
