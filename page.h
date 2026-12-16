// The phone's page.  One file, nothing fetched from outside: the phone is on the
// quad's own Wi-Fi and has no internet while it is.  (Its three fonts come from this
// XIAO too: fonts.h.)
//
// Version 1.3, fourth look (1 December 2026).  The owner's reference is a drone app's
// dashboard and specification screens, drawn for a phone held upright.  Verdicts so far: the
// second look ("completely different from what UI I gave you") took only its colours and
// typefaces; the third used its pieces but arranged them as a cockpit with a glass panel at
// each side ("still not right": the whole arrangement, and the sizes and lettering).  Asked
// whether upright or sideways, the owner: "keep landscape, improvise UI".
// So this is the reference's arrangement brought sideways:
//   one big picture in the middle, the title centred over its top, the state pill centred
//   at its foot, as the reference's title, drone and "Connected" pill stand;
//   a glass tile in the top left corner, the red tile in the top right one;
//   the large figure with its ring and the glowing line that steps up, at the left;
//   two figure cards cut away round a yellow round button, at the right;
//   no panels: the two sticks stand free on the background, under those;
//   a glass bar across the whole bottom, cut away round its raised yellow round button,
//   with the strip of tabs (the chosen one yellow) at its left end;
//   larger lettering throughout, measured off the reference.
//   left stick:  up / down, turn        right stick:  forward / back, left / right
// Everything the page can ask for goes through /c, exactly as before; the pilot decides.
// Fifth look (2 December 2026): the same look, made plain for a first-timer, after the owner's
// "navigation is fucked up, buttons too complicated to understand for first timer":
//   CODE is a yellow button of its own in the top left (it was three taps deep in Settings),
//   beside a "?" that opens How to fly (shown by itself the first time on each phone, on the
//   ground only) and the gear for the organiser's settings; the round button says HOLD / TAKE
//   OFF and TAP / LAND, with arrows; "turn left" and "turn right" are written out; the code
//   switch is labelled YOUR CODE, and a tap it cannot take says why instead of doing nothing;
//   "motors off" / "motors on" in place of the flight mode's name; Video is on or off (its size
//   moved to the organiser's settings, and Track with it).
// 9 December 2026: a wrench tile before CODE opens the set-up page (/setup) for a freshly built quad. It
//   shows only on the ground; a yellow dot on it means this flight controller's set-up is not finished.
//   (A tile and not a labelled chip: on the owner's iPhone 13 held sideways the row of tools is 243 px
//   wide, and SETUP as a chip pushed "?" under the picture and the gear out of sight.)
#pragma once
#include <pgmspace.h>

static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent"><meta name="theme-color" content="#0c1b23">
<title>HF150</title>
<style>
@font-face{font-family:CP;font-weight:500;src:url(/f/cp500.woff2) format('woff2');font-display:swap}
@font-face{font-family:CP;font-weight:600;src:url(/f/cp600.woff2) format('woff2');font-display:swap}
@font-face{font-family:MO;font-weight:500;src:url(/f/mo500.woff2) format('woff2');font-display:swap}
:root{--y:#E7E43E;--g:#69E77F;--ink:#fff;--dim:#9db1af;--bg:#0c1b23;--card:rgba(255,255,255,.115);--red:#ff5a5a;--amber:#ffb547;--dk:#1b2410;
--cp:CP,'Chakra Petch',ui-sans-serif,system-ui,sans-serif;--mo:MO,Montserrat,ui-sans-serif,system-ui,sans-serif}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
html,body{height:100%;overflow:hidden;background:var(--bg);color:var(--ink);font:500 12px/1.3 var(--mo);overscroll-behavior:none;-webkit-user-select:none;user-select:none;touch-action:none}
button,select,input{font:inherit;color:inherit}
button{border:0;background:none;cursor:pointer}
svg{display:block}
.ic{fill:none;stroke:currentColor;stroke-width:1.7;stroke-linecap:round;stroke-linejoin:round}
#sa{position:fixed;left:0;top:0;visibility:hidden;pointer-events:none;padding:env(safe-area-inset-top,0px) env(safe-area-inset-right,0px) env(safe-area-inset-bottom,0px) env(safe-area-inset-left,0px)}
#app{position:fixed;left:0;top:0;transform-origin:0 0;display:flex;flex-direction:column;gap:8px;padding:8px 12px;overflow:hidden;
background:radial-gradient(70% 115% at 0 0,#0a4a52 0,rgba(10,74,82,0) 68%),radial-gradient(62% 105% at 100% 100%,#4b5b2c 0,rgba(75,91,44,0) 70%),var(--bg)}
#stage{flex:1;min-height:0;display:grid;grid-template-columns:var(--side,220px) auto var(--side,220px);justify-content:space-between;gap:12px}
.zone{position:relative;display:flex;flex-direction:column;min-width:0;min-height:0}
/* ---- the two corners: a glass tile, the red tile */
.tile{flex:none;width:44px;height:44px;border-radius:13px;background:var(--card);display:grid;place-items:center}
.tile svg{width:21px;height:21px}
.tile b{font:600 20px/1 var(--cp)}
.tools{flex:none;display:flex;gap:5px;align-items:center}
.chip{flex:none;height:44px;padding:0 15px 0 12px;border-radius:13px;background:var(--card);box-shadow:inset 0 0 0 1.5px rgba(231,228,62,.55);color:#fff;display:flex;align-items:center;gap:8px;font:600 13px/1 var(--cp);letter-spacing:.12em;text-decoration:none}
.chip svg{width:19px;height:19px;stroke-width:2.1;color:var(--y)}
.chip.dim{opacity:.4;box-shadow:none}
#setupbtn{position:relative;color:#fff;text-decoration:none}
#setupbtn.need{box-shadow:inset 0 0 0 1.5px rgba(231,228,62,.55);color:var(--y)}
#setupbtn.need:after{content:'';position:absolute;top:6px;right:6px;width:8px;height:8px;border-radius:50%;background:var(--y);box-shadow:0 0 7px var(--y)}
#kill{align-self:flex-end;flex:none;height:44px;padding:0 12px;border-radius:13px;background:rgba(255,90,90,.16);box-shadow:inset 0 0 0 1.5px rgba(255,90,90,.6);color:#ff9d9d;font:600 10px/1.2 var(--cp);letter-spacing:.13em;text-align:center;white-space:nowrap}
#kill.arm{background:var(--red);color:#fff}
/* ---- left: the large figure with its ring, the glowing line that steps up, the stick under it */
.deck{position:relative;flex:1;min-height:0;margin-top:8px}
.deck>svg{position:absolute;left:0;top:0;width:100%;height:100%;overflow:visible;pointer-events:none}
#dky{filter:drop-shadow(0 0 5px rgba(231,228,62,.9))}
.gauge{position:absolute;left:0;top:0;height:46px;display:flex;align-items:center;gap:8px;white-space:nowrap}
.gauge svg{width:38px;height:38px;flex:none}
.gauge b{font:600 30px/1 var(--cp);font-variant-numeric:tabular-nums}
.gauge span{display:flex;flex-direction:column;gap:5px;font:500 10px/1 var(--cp);letter-spacing:.2em;text-transform:uppercase;color:#e3ebe9}
.gauge i{font-style:normal}
#bars{position:absolute;height:38px}
.pad{position:absolute;left:0;right:0;bottom:0;display:grid;place-items:center}
/* ---- a stick: the quad moves only while a thumb is on it */
.stick{position:relative;width:150px;height:150px;border-radius:50%;touch-action:none;background:radial-gradient(circle,rgba(255,255,255,.085) 0 31%,rgba(255,255,255,.04) 31.5% 100%)}
.stick:before{content:'';position:absolute;inset:0;border-radius:50%;border:1px solid rgba(255,255,255,.17)}
.knob{position:absolute;left:50%;top:50%;width:38%;height:38%;margin:-19% 0 0 -19%;border-radius:50%;background:#14282d;border:2px solid var(--y);box-shadow:0 6px 18px rgba(0,0,0,.4);display:grid;place-items:center;transition:transform .1s ease-out}
.knob:after{content:'';width:24%;height:24%;border-radius:50%;background:var(--y)}
.stick.on .knob{background:var(--y);transition:none;box-shadow:0 0 26px rgba(231,228,62,.45)}
.stick.on .knob:after{background:var(--dk)}
.stick em{position:absolute;display:flex;flex-direction:column;align-items:center;gap:3px;font:600 8.5px/1 var(--cp);font-style:normal;letter-spacing:.16em;color:#e3ebe9;text-transform:uppercase;pointer-events:none}
.stick em:before{content:'';width:7px;height:7px;border-radius:50%;border:1.5px solid #fff;background:rgba(255,255,255,.3)}
.stick .n{top:6%;left:50%;transform:translateX(-50%)}.stick .s{bottom:6%;left:50%;transform:translateX(-50%);flex-direction:column-reverse}
.stick .w{left:5%;top:50%;transform:translateY(-50%)}.stick .e{right:5%;top:50%;transform:translateY(-50%)}
.stick em span{text-align:center;line-height:1.15}
/* ---- the middle: one big picture, the title over its top, the state pill at its foot */
#view{position:relative;align-self:center;border-radius:20px;overflow:hidden;background:#06141a;box-shadow:0 0 0 1px rgba(255,255,255,.07),0 16px 40px rgba(0,0,0,.4)}
#cv{display:block}
#view:before,#view:after{content:'';position:absolute;left:0;right:0;pointer-events:none}
#view:before{top:0;height:84px;background:linear-gradient(rgba(5,14,18,.78),rgba(5,14,18,0))}
#view:after{bottom:0;height:70px;background:linear-gradient(rgba(5,14,18,0),rgba(5,14,18,.8))}
.ttl{min-width:0;display:flex;flex-direction:column;gap:5px}
.ttl b{font:600 20px/1 var(--cp);letter-spacing:.08em;text-transform:uppercase;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:100%}
.ttl span{font:500 11.5px/1 var(--mo);letter-spacing:.06em;color:#c3d1cf;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:100%}
#view .ttl{position:absolute;z-index:1;left:10px;right:10px;top:13px;align-items:center;text-align:center;pointer-events:none}
.pill{position:absolute;z-index:1;left:50%;bottom:15px;transform:translateX(-50%);height:32px;display:flex;align-items:center;gap:7px;padding:0 13px 0 10px;border-radius:16px;background:rgba(10,30,34,.84);white-space:nowrap}
.pill svg{flex:none;width:18px;height:18px}
.pill b{font:600 12.5px/1 var(--cp);letter-spacing:.05em}
#tag{position:absolute;z-index:1;left:10px;right:10px;top:62px;display:flex;justify-content:center;gap:5px;flex-wrap:wrap;pointer-events:none}
#tag span{padding:4px 9px;border-radius:10px;background:rgba(9,26,30,.82);font:600 9px/1 var(--cp);letter-spacing:.12em;text-transform:uppercase}
#tag .r{color:#ff9a9a}#tag .y{color:var(--y)}#tag .g{color:var(--g)}
#msg{position:absolute;z-index:2;left:50%;bottom:55px;transform:translateX(-50%);width:max-content;max-width:94%;padding:7px 13px;border-radius:16px;background:rgba(9,26,30,.92);text-align:center;font:600 12px/1.25 var(--cp);letter-spacing:.03em;display:none}
#msg.s{display:block}#msg.w{color:var(--amber)}
#msg small{display:block;margin-top:2px;font:500 10px/1.2 var(--mo);letter-spacing:0;color:var(--dim);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
/* ---- right: two figures cut away round the yellow Stop, the stick under them */
.grid{--cut:33px;position:relative;flex:none;margin-top:8px;display:grid;grid-template-columns:1fr 1fr;gap:12px}
.spec{height:66px;padding:0 8px 0 14px;border-radius:14px;background:var(--card);display:flex;flex-direction:column;justify-content:center;gap:7px;min-width:0}
.spec+.spec{align-items:flex-end;padding:0 14px 0 8px}
.spec b{font:600 24px/1 var(--cp);white-space:nowrap;font-variant-numeric:tabular-nums}
.spec b i{font:500 12px/1 var(--mo);font-style:normal;color:#dfe8e6;margin-left:3px}
.spec em{font:500 9.5px/1 var(--mo);font-style:normal;letter-spacing:.12em;color:var(--dim);text-transform:uppercase;white-space:nowrap}
.spec:nth-child(1){-webkit-mask:radial-gradient(circle var(--cut) at calc(100% + 6px) 50%,transparent calc(var(--cut) - 1px),#000 var(--cut));mask:radial-gradient(circle var(--cut) at calc(100% + 6px) 50%,transparent calc(var(--cut) - 1px),#000 var(--cut))}
.spec:nth-child(2){-webkit-mask:radial-gradient(circle var(--cut) at -6px 50%,transparent calc(var(--cut) - 1px),#000 var(--cut));mask:radial-gradient(circle var(--cut) at -6px 50%,transparent calc(var(--cut) - 1px),#000 var(--cut))}
#stop{position:absolute;left:50%;top:50%;width:52px;height:52px;margin:-26px 0 0 -26px;border-radius:50%;background:var(--y);color:var(--dk);font:600 12px/1 var(--cp);letter-spacing:.08em;box-shadow:0 4px 12px rgba(0,0,0,.3)}
#stop:after{content:'';position:absolute;inset:-8px;border-radius:50%}
/* ---- the bar across the whole bottom: the strip of tabs, Track, the round button, Video, what your code says */
#nav{position:relative;flex:none;height:56px;display:grid;grid-template-columns:minmax(0,1fr) 84px 92px 84px minmax(0,1fr);align-items:center;padding:0 14px}
#nav>i{position:absolute;inset:0;border-radius:18px;background:var(--card);-webkit-mask:radial-gradient(circle 37px at 50% 11px,transparent 36px,#000 37px);mask:radial-gradient(circle 37px at 50% 11px,transparent 36px,#000 37px)}
.strip{position:relative;display:flex;gap:13px;justify-self:start;margin-left:5px}
.strip button{position:relative;height:30px;padding:0 11px;border-radius:8px;background:#34464a;box-shadow:0 0 0 5px rgba(132,152,154,.5);font:600 11.5px/1 var(--cp);letter-spacing:.06em;white-space:nowrap}
.strip button+button:before{content:'';position:absolute;left:-8px;width:3px;top:8px;bottom:8px;background:rgba(132,152,154,.5)}
.strip button.on{background:var(--y);color:var(--dk)}
.strip #ai2.on{background:var(--g);color:#06210c}
.strip button:disabled,.strip button.dim{color:rgba(255,255,255,.38)}
#nav .strip{align-self:end;margin-bottom:8px}
#codelbl{position:absolute;left:19px;top:4px;font:600 8px/1 var(--cp);font-style:normal;letter-spacing:.2em;color:#c3d1cf;pointer-events:none}
.item{position:relative;height:100%;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:5px;font:600 11px/1 var(--cp);letter-spacing:.05em}
.item svg{width:22px;height:22px}
.item.on{color:var(--y)}.item.off{opacity:.5}
#go{position:absolute;left:50%;top:-18px;width:58px;height:58px;margin-left:-29px;border-radius:50%;background:var(--y);color:var(--dk);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:1px;box-shadow:0 6px 16px rgba(0,0,0,.35)}
#go .ic{width:24px;height:24px;stroke-width:2.1}
#goin{font:600 8px/1 var(--cp);font-style:normal;letter-spacing:.14em}
#go .b,#go.land .a{display:none}#go.land .b{display:inline}
#go:disabled{background:#59683c;color:rgba(0,0,0,.5);box-shadow:none}
#go .pr{position:absolute;left:-5px;top:-5px;width:68px;height:68px;transform:rotate(-90deg)}
#golbl{position:absolute;left:50%;bottom:4px;transform:translateX(-50%);font:600 8.5px/1 var(--cp);font-style:normal;letter-spacing:.16em;white-space:nowrap;color:#e3ebe9;pointer-events:none}
#go:active:not(:disabled),#stop:active{filter:brightness(1.12)}
#cap{position:relative;justify-self:end;min-width:0;max-width:100%;text-align:right;padding-left:16px}
#cap b{display:block;font:600 11.5px/1.2 var(--cp);letter-spacing:.05em;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#cap span{display:block;margin-top:3px;font:500 10px/1.2 var(--mo);color:#b9c8c5;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
/* ---- the drawer: limits, sensor check, what your code wrote */
#drawer{position:absolute;left:0;top:0;bottom:0;width:min(62%,calc(488px + var(--pl,12px)));z-index:5;display:none;flex-direction:column;gap:10px;padding:8px 14px 10px var(--pl,12px);
background:radial-gradient(90% 120% at 0 0,#0b464e 0,rgba(11,70,78,0) 70%),#0d2026;box-shadow:18px 0 40px rgba(0,0,0,.5);touch-action:pan-y}
#drawer.open{display:flex}
.head{flex:none;height:44px;display:flex;align-items:center;gap:11px;min-width:0}
#drawer .ttl b{font-size:18px}#drawer .ttl span{color:var(--dim)}
#drawer .strip{align-self:flex-start;margin:5px 0 3px 5px}
.pane{display:none;flex:1;min-height:0;overflow:auto;-webkit-overflow-scrolling:touch}
.pane.on{display:block}
.pane label,.pane .row{display:flex;align-items:center;justify-content:space-between;gap:10px;min-height:44px;padding:5px 8px 5px 14px;margin-bottom:6px;border-radius:12px;background:var(--card);font:500 12.5px/1.2 var(--mo)}
.btn.on{background:var(--g);color:#06210c}
.pane input[type=number],.pane select{width:86px;height:33px;border:0;border-radius:9px;background:rgba(4,16,20,.5);text-align:center;font:600 16px/1 var(--cp);-webkit-user-select:text;user-select:text;-webkit-appearance:none;appearance:none}
.pane select{width:auto;max-width:160px;padding:0 12px;font-size:12px;letter-spacing:.06em;text-transform:uppercase}
.pane input[type=checkbox]{width:22px;height:22px;margin-right:8px;accent-color:var(--y)}
.btn{flex:none;height:33px;padding:0 14px;border-radius:9px;background:var(--y);color:var(--dk);font:600 11.5px/1 var(--cp);letter-spacing:.08em;text-transform:uppercase}
a.btn{display:inline-flex;align-items:center;text-decoration:none}
#codehint{margin:0 2px 8px}
#chk{font:600 16px/1.4 var(--cp);letter-spacing:.03em;font-variant-numeric:tabular-nums;margin:4px 2px 2px}
#sens{font:500 11.5px/1.4 var(--mo);color:#dfe9e7;margin:0 2px 10px}
.pane p{font:500 11.5px/1.5 var(--mo);color:var(--dim);margin:10px 2px}
#aitop{padding:10px 14px;border-radius:12px;background:var(--card);margin-bottom:8px}
#aitop b{display:block;font:600 13px/1.3 var(--cp);letter-spacing:.05em}#aitop span{display:block;margin-top:3px;font:500 11px/1.4 var(--mo);color:var(--dim)}
#ailog{padding:0 4px;font:500 11px/1.5 var(--mo);color:#dfe9e7;white-space:pre-line}
#lost{position:absolute;inset:0;z-index:9;display:none;flex-direction:column;align-items:center;justify-content:center;gap:8px;padding:30px;text-align:center;background:rgba(8,20,25,.95)}
#lost b{font:600 22px/1.2 var(--cp);letter-spacing:.1em;text-transform:uppercase}
#lost span{font:500 13px/1.45 var(--mo);color:var(--dim);max-width:430px}
/* ---- How to fly: one screen, on the ground only */
#howto,#nohold{position:absolute;inset:0;z-index:8;display:none;align-items:center;justify-content:center;padding:14px 26px;background:rgba(8,20,25,.96)}
#howto .hw,#nohold .hw{display:grid;grid-template-columns:1.3fr 1fr;gap:12px 34px;max-width:790px}
#howto h2,#nohold h2{grid-column:1/-1;font:600 21px/1 var(--cp);letter-spacing:.1em;text-transform:uppercase}
#howto ol,#nohold ol{list-style:none;display:flex;flex-direction:column;gap:9px;counter-reset:n}
#howto li,#nohold li{position:relative;padding-left:28px;font:500 12.5px/1.4 var(--mo);color:#dfe9e7;counter-increment:n}
#howto li:before,#nohold li:before{content:counter(n);position:absolute;left:0;top:0;width:19px;height:19px;border-radius:50%;background:var(--y);color:var(--dk);display:grid;place-items:center;font:600 11px/1 var(--cp)}
#howto b,#nohold b{font-family:var(--cp);font-weight:600;letter-spacing:.04em;color:#fff}
#howto .side,#nohold .side{display:flex;flex-direction:column;gap:9px}
#howto p,#nohold p{font:500 12.5px/1.4 var(--mo);color:#dfe9e7}
#howto .btn,#nohold .btn{align-self:flex-start;height:40px;padding:0 26px;margin-top:4px;font-size:13px}
#trimpad{display:grid;grid-template-columns:repeat(3,46px);gap:6px}#trimpad button{height:38px;border-radius:9px;background:var(--card);color:#fff;font:600 15px/1 var(--cp)}#trimpad i{display:block}
#nohold .row2{display:flex;gap:10px;align-items:center}#nohold .btn.q{background:var(--card);color:#fff}#nohold .btn:disabled{opacity:.4}
/* ---- a narrow phone */
.nar .ttl b{font-size:17px}.nar .gauge b{font-size:25px}.nar .gauge svg{width:32px;height:32px}.nar .gauge span{font-size:8.5px}
.nar .grid{--cut:29px;gap:10px}.nar .spec{height:58px;padding:0 4px 0 10px}.nar .spec+.spec{padding:0 10px 0 4px}.nar .spec b{font-size:18px}.nar .spec b i{font-size:9px;margin-left:2px}.nar .spec em{font-size:7.5px;letter-spacing:.06em}
.nar #stop{width:46px;height:46px;margin:-23px 0 0 -23px;font-size:11px}
.nar #nav{grid-template-columns:minmax(0,1fr) 68px 96px 68px minmax(0,1fr);padding:0 8px}
.nar .item{font-size:10px;gap:4px}.nar .item svg{width:20px;height:20px}.nar #golbl{font-size:8px;letter-spacing:.14em}
.nar #cap{padding-left:14px}.nar #cap b{font-size:10.5px}.nar #cap span{font-size:9.5px}
.nar .chip{padding:0 11px 0 9px;font-size:11.5px;letter-spacing:.1em}.nar .tools{gap:5px}
.nar .strip{gap:10px;margin-left:4px}.nar .strip button{height:28px;padding:0 7px;font-size:10px;letter-spacing:.04em;box-shadow:0 0 0 4px rgba(132,152,154,.5)}.nar .strip button+button:before{left:-6px;width:2px}
</style></head><body>
<i id="sa"></i>
<div id="app">
 <div id="stage">
  <section class="zone" id="zL">
   <div class="tools">
    <a class="tile" id="setupbtn" href="/setup" aria-label="Set up this quad" title="Set up this quad"><svg class="ic" viewBox="0 0 24 24"><path d="M14.6 5.4a4.2 4.2 0 0 0-5.3 5.3L4.2 15.8a1.9 1.9 0 0 0 2.7 2.7l5.1-5.1a4.2 4.2 0 0 0 5.3-5.3l-2.6 2.6-2.3-.4-.4-2.3z"/></svg></a>
    <a class="chip" id="codebtn" href="/code"><svg class="ic" viewBox="0 0 24 24"><path d="M8.5 7 3.5 12l5 5M15.5 7l5 5-5 5M13.5 4.5l-3 15"/></svg><span>CODE</span></a>
    <button class="tile" id="help" aria-label="How to fly"><b>?</b></button>
    <button class="tile" id="gear" aria-label="Organiser settings"><svg class="ic" viewBox="0 0 24 24"><path d="M4 7h9M17 7h3M4 17h3M11 17h9"/><circle cx="15" cy="7" r="2.2"/><circle cx="9" cy="17" r="2.2"/></svg></button>
   </div>
   <div class="deck" id="deckL">
    <svg><defs><linearGradient id="lg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".1"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></linearGradient></defs><path id="dkf" fill="url(#lg)"/><path id="dkg" fill="none" stroke="rgba(255,255,255,.2)" stroke-width="1.5"/><path id="dky" fill="none" stroke="#E7E43E" stroke-width="2.2" stroke-linecap="round"/></svg>
    <div class="gauge" id="gauge">
     <svg viewBox="0 0 38 38"><circle cx="19" cy="19" r="15" fill="#10282d" stroke="rgba(255,255,255,.13)" stroke-width="3"/><circle id="arc" cx="19" cy="19" r="15" fill="none" stroke="#E7E43E" stroke-width="3" stroke-linecap="round" stroke-dasharray="0 200" transform="rotate(135 19 19)"/><circle cx="19" cy="19" r="2" fill="#E7E43E"/></svg>
     <b id="volt">-</b><span><i>volts</i><i id="cells">battery</i></span>
    </div>
    <canvas id="bars" width="88" height="76"></canvas>
    <div class="pad" style="top:58px"><div class="stick" id="stL"><div class="knob"></div><em class="n">up</em><em class="s">down</em><em class="w"><span>turn<br>left</span></em><em class="e"><span>turn<br>right</span></em></div></div>
   </div>
  </section>
  <section id="view">
   <canvas id="cv" width="480" height="480"></canvas>
   <div class="ttl"><b id="qname">HF150</b><span id="mode">connecting</span></div>
   <div id="tag"></div>
   <div id="msg"></div>
   <div class="pill"><svg class="ic" id="sico" viewBox="0 0 24 24"><circle cx="12" cy="12" r="1.7" fill="currentColor"/><path d="M8.3 8.3a5.2 5.2 0 0 0 0 7.4M15.7 8.3a5.2 5.2 0 0 1 0 7.4M5.6 5.6a9 9 0 0 0 0 12.8M18.4 5.6a9 9 0 0 1 0 12.8"/></svg><b id="state">...</b></div>
  </section>
  <section class="zone" id="zR">
   <button id="kill"><span>MOTORS<br>OFF</span></button>
   <div class="grid" id="grid">
    <div class="spec"><b><span id="alt">-</span><i>m</i></b><em>height</em></div>
    <div class="spec" id="distc"><b><span id="dist">-</span><i id="distu">m</i></b><em id="distl">from start</em></div>
    <button id="stop">STOP</button>
   </div>
   <div class="deck"><div class="pad" style="top:0"><div class="stick" id="stR"><div class="knob"></div><em class="n">forward</em><em class="s">back</em><em class="w">left</em><em class="e">right</em></div></div></div>
  </section>
 </div>
 <nav id="nav"><i></i>
  <em id="codelbl">YOUR CODE</em>
  <div class="strip"><button id="ai0">OFF</button><button id="ai1">DRY RUN</button><button id="ai2">LIVE</button></div>
  <span></span>
  <span></span>
  <button class="item" id="pic"><svg class="ic" viewBox="0 0 24 24"><path d="M4 8.5h3l1.5-2.5h7L17 8.5h3v10H4z"/><circle cx="12" cy="13" r="3.2"/></svg><span id="piclbl">Video</span></button>
  <div id="cap"><b id="aistat"></b><span id="aiwant"></span></div>
  <button id="go" aria-label="Take off or land"><svg class="pr" viewBox="0 0 68 68"><circle id="prc" cx="34" cy="34" r="32" fill="none" stroke="#fff" stroke-width="3" stroke-linecap="round" stroke-dasharray="201" stroke-dashoffset="201"/></svg>
   <svg class="ic" viewBox="0 0 24 24"><g class="a"><path d="M12 16V4M7 9l5-5 5 5M5 20h14"/></g><g class="b"><path d="M12 4v11m-5-5 5 5 5-5M5 20h14"/></g></svg><i id="goin">HOLD</i></button>
  <em id="golbl">TAKE OFF</em>
 </nav>
 <aside id="drawer">
  <div class="head">
   <button class="tile" id="shut" aria-label="Back"><svg class="ic" viewBox="0 0 24 24"><path d="M19 12H5m6-6-6 6 6 6"/></svg></button>
   <div class="ttl"><b>Organiser</b><span>limits, checks, picture, demo</span></div>
  </div>
  <div class="strip" id="tabs"><button data-t="lim" class="on">LIMITS</button><button data-t="chk">SENSOR CHECK</button><button data-t="log">CODE LOG</button></div>
  <div class="pane on" id="p_lim">
   <label>Take-off height, m <input type="number" id="s_alt" step="0.1" min="0.5" max="1.1"></label>
   <label>Highest, m <input type="number" id="s_maxalt" step="0.1" min="0.6" max="1.2"></label>
   <label>Speed, m/s <input type="number" id="s_speed" step="0.05" min="0.05" max="0.5"></label>
   <label>Leash from the start, m <input type="number" id="s_leash" step="0.1" min="0.3" max="1.2"></label>
   <label>Weakest detection used, % <input type="number" id="s_score" step="5" min="0" max="100"></label>
   <label>Track which object <select id="cls"><option value="-1">any object</option></select></label>
   <label>Keep my distance to the target <input type="checkbox" id="s_dist"></label>
   <label>Camera is upside down: turn its picture <input type="checkbox" id="s_flip"></label>
   <label>Video picture <select id="picq"><option value="3">fast · 240</option><option value="1">sharp · 480</option><option value="2">HD · 640</option></select></label>
   <div class="row">Built-in tracking, a demo (not with LIVE) <button id="track" class="btn"><span id="tracklbl">Track</span></button></div>
   <label id="fullrow">Whole screen, locked sideways <button id="full" class="btn">Full screen</button></label>
  </div>
  <div class="pane" id="p_chk">
   <div id="chk">-</div>
   <div id="sens"></div>
   <button id="zero" class="btn">Zero here</button>
   <p>Propellers OFF. The flight controller only counts movement while it is armed, so: hold the yellow take-off button, and when the motors run lift the quad by hand, level, to 70 cm above a patterned floor in good light. Carry it one metre the way the camera looks: Forward must read about +1. One metre to its right: Right must read about +1. Then land. A wrong sign means the flow sensor's direction is set wrong: do not fly.</p>
  </div>
  <div class="pane" id="p_log"><div id="aitop"><b id="aistat2"></b><span id="aiwant2"></span></div><label id="coderow">Write Python code for the quad <a id="codelink" class="btn" href="/code">Open</a></label><p id="codehint">On a laptop or a second phone, joined to this Wi-Fi: 192.168.4.1/code</p><div id="ailog"></div></div>
 </aside>
 <div id="howto"><div class="hw">
  <h2>How to fly</h2>
  <ol>
   <li><b>Take off:</b> hold the yellow round button until its white ring closes. The quad climbs to 0.8 m and holds its place by itself.</li>
   <li><b>Move:</b> drag the yellow dot of a stick. Left stick: up, down, turn. Right stick: forward, back, left, right. Let go and it holds still.</li>
   <li><b>STOP</b> (yellow, right): it holds still at once, and your code is switched off.</li>
   <li><b>Land:</b> tap the round button again.</li>
   <li><b>MOTORS OFF</b> (red, top right): emergencies only. Two taps: the motors stop and it falls.</li>
  </ol>
  <div class="side">
   <p><b>The wrench</b> (top left) sets up a freshly built quad, step by step; a yellow dot on it means its set-up is not finished. <b>CODE</b> opens the page for your code. Both on the ground only.</p>
   <p><b>YOUR CODE</b> (bottom left). <b>OFF:</b> your code cannot move the quad. <b>DRY RUN:</b> the line at the bottom right shows what it asks for, and nothing moves. <b>LIVE:</b> your code flies the quad, only while it hovers, with an instructor beside you.</p>
   <p>When a button cannot do what you ask, the reason shows over the picture.</p>
   <button class="btn" id="gotit">Got it</button>
  </div>
 </div></div>
 <div id="nohold"><div class="hw">
  <h2>No position hold</h2>
  <ol>
   <li><b>This quad has no flow sensor.</b> Nothing holds it in place: it slides, and you bring it back with the right stick, all the time.</li>
   <li><b>A stick tips it</b> a few degrees, and tips it back when you let go. That slows it down; it does not stop where it is.</li>
   <li><b>Its height</b> is the barometer's guess. Keep it low, and expect it to wander.</li>
   <li><b>Your code</b> is not flown on this quad. DRY RUN still shows what it asks for.</li>
  </ol>
  <div class="side">
   <p><b>Trim.</b> If it slides the same way after every take-off, land, tap the arrow that points against the slide, and take off again.</p>
   <div class="row2"><div id="trimpad"><i></i><button id="tf">&#9650;</button><i></i><button id="tl">&#9664;</button><button id="tz">0</button><button id="tr">&#9654;</button><i></i><button id="tb">&#9660;</button><i></i></div><p id="trimv">Trim: none</p></div>
   <div class="row2"><button class="btn" id="nh_go">Take off without hold</button><button class="btn q" id="nh_no">Not now</button></div>
  </div>
 </div></div>
 <div id="lost"><b>No answer from the quad</b><span>It stops by itself, and lands after 8 seconds without the phone. Stay on its Wi-Fi.</span></div>
</div>
<script>
const $=id=>document.getElementById(id);
let S=null,fails=0,jog={f:0,r:0,u:0,t:0},jogTimer=null,editing=0,killAt=0,ROT=false,SC=1;
const get=u=>fetch(u,{cache:'no-store'}).then(r=>r.json());
function cmd(q){return get('/c?'+q).then(r=>{if(!r.ok)flash(r.why);return r}).catch(()=>{})}
let flashMsg='',flashAt=0;function flash(t){flashMsg=t;flashAt=Date.now()}
const esc=t=>String(t).replace(/&/g,'&amp;').replace(/</g,'&lt;');
const app=$('app'),TOUCH=matchMedia('(pointer: coarse)').matches||navigator.maxTouchPoints>0;
// A phone's notch, rounded corners and home bar: the page keeps clear of them (they are told
// for the upright phone, so for the turned page they are turned too).
let PX=24,PY=16;
function fit(){const w=innerWidth,h=innerHeight;ROT=h>w&&TOUCH;SC=1;
  let W=ROT?h:w,H=ROT?w:h,t='none';
  if(ROT)t='translateX('+w+'px) rotate(90deg)';
  else if(h>w||w<600){SC=w/844;W=844;H=Math.max(390,Math.min(h/SC,470));t='translateY('+Math.max(0,(h-H*SC)/2)+'px) scale('+SC+')'}
  const c=getComputedStyle($('sa')),a=[c.paddingTop,c.paddingRight,c.paddingBottom,c.paddingLeft].map(v=>parseFloat(v)||0);
  const p=SC!=1?[0,0,0,0]:(ROT?[a[1],a[2],a[3],a[0]]:a);      // top, right, bottom, left of the page as it is laid out
  const pt=Math.max(8,p[0]),pr=Math.max(12,p[1]),pb=Math.max(8,p[2]),pl=Math.max(12,p[3]);
  app.style.padding=pt+'px '+pr+'px '+pb+'px '+pl+'px';app.style.setProperty('--pl',pl+'px');PX=pl+pr;PY=pt+pb;
  app.classList.toggle('nar',W-PX<740);
  app.style.width=W+'px';app.style.height=H+'px';app.style.transform=t;size()}
addEventListener('resize',fit);addEventListener('orientationchange',()=>setTimeout(fit,250));
const COL={NO_LINK:'#93a8a6',STANDBY:'#69E77F',STARTING:'#E7E43E',FLYING:'#69E77F',LANDING:'#E7E43E',PILOT:'#c9a4ff'};
const NAME={NO_LINK:'No flight controller',STANDBY:'Standing by',STARTING:'Taking off',FLYING:'Flying',LANDING:'Landing',PILOT:'Pilot has control'};
let GW=0,BAR=[],barAt=0,BN=6;
// columns of five dots: how full the battery was at each of the last readings, ten seconds apart
function bars(){const c=$('bars'),g=c.getContext('2d');g.clearRect(0,0,c.width,76);
  for(let i=0;i<BN;i++){const v=BAR[BAR.length-BN+i],n=v===undefined?-1:Math.round(v*5);
    for(let j=0;j<5;j++){g.fillStyle=j<n?(n<2?'#ff5a5a':'#E7E43E'):'rgba(255,255,255,.16)';g.beginPath();g.roundRect?g.roundRect(i*15,60-j*15,10,10,2.5):g.rect(i*15,60-j*15,10,10);g.fill()}}}
function show(s){S=s;
  $('sico').style.color=COL[s.state]||'#93a8a6';
  $('state').textContent=NAME[s.state]||s.state;
  $('qname').textContent=s.id||'HF150';
  $('mode').textContent=s.link?(s.armed?'motors on':'motors off'):'no flight controller';
  // a quad with no flow sensor has only the barometer's height: shown to one place, marked as about
  $('alt').textContent=s.altok?s.alt.toFixed(2):(s.nosensor&&s.baltok?'~'+s.balt.toFixed(1):'-');
  const v=s.volt>0.5&&s.volt<30,per=v&&s.cells?s.volt/s.cells:0,f=per?Math.max(.03,Math.min(1,(per-3.3)/.9)):0;
  $('volt').textContent=v?s.volt.toFixed(1):'-';
  $('cells').textContent=v&&s.cells?(s.cells+'S pack'):'battery';
  $('arc').setAttribute('stroke-dasharray',(f*70.7).toFixed(1)+' 200');$('arc').setAttribute('stroke',per&&per<3.5?'#ff5a5a':'#E7E43E');
  if($('gauge').offsetWidth!=GW){GW=$('gauge').offsetWidth;deck()}
  if(v&&Date.now()-barAt>=10000){barAt=Date.now();BAR.push(f);if(BAR.length>6)BAR.shift();bars()}
  $('dist').textContent=s.posok?s.dist.toFixed(2):(s.nosensor?'trim':'-');$('distu').textContent=s.nosensor?'':'m';$('distl').textContent=s.nosensor?'on ground':'from start';
  {const t=s.trim||[0,0],a=[];if(t[0])a.push(Math.abs(t[0]).toFixed(2)+'° '+(t[0]>0?'forward':'back'));if(t[1])a.push(Math.abs(t[1]).toFixed(2)+'° '+(t[1]>0?'right':'left'));
   $('trimv').textContent='Trim: '+(a.length?a.join(', '):'none');$('nh_go').disabled=!(s.state=='STANDBY'&&!s.ready);if(!s.nosensor)nh(false)}
  $('sens').textContent='Flight mode '+(s.link?s.mode+(s.armed?', armed':', disarmed'):'-')+' · flow quality '+(s.flowok?s.flowq:'-')+' · camera '+((s.ai&&s.visage>=0&&s.visage<=1500)?s.ai.vis.fps.toFixed(0):'-')+' results a second · picture '+s.img[0]+' × '+s.img[1];
  let m='',w=1;
  if(Date.now()-flashAt<3500)m=flashMsg;
  else if(s.state=='STANDBY'&&s.ready)m='Not ready: '+s.ready;
  else if(s.state=='STANDBY'&&s.hint)m='Likely to be refused: '+s.hint;
  else if(s.state=='STANDBY'&&s.nosensor)m='No flow sensor: this quad flies without position hold';
  else if(s.leash)m='At the end of the leash';
  else if(s.ceil)m='At the height limit';
  else if(s.noteage>=0&&s.noteage<6000&&s.note.toLowerCase()!=(NAME[s.state]||'').toLowerCase()){m=s.note;w=0}
  else if(s.nohold)m='No position hold: keep it in place by hand';
  $('msg').classList.toggle('w',!!(w&&m));$('msg').classList.toggle('s',!!m);
  const fcm=(s.fcage>=0&&s.fcage<8000&&s.fcmsg)?('<small>flight controller: '+esc(s.fcmsg)+'</small>'):'';
  $('msg').innerHTML=esc(m)+fcm;
  goShow(s);
  const ground=s.state=='STANDBY'||s.state=='NO_LINK';      // leaving this page in flight would land the quad
  $('codebtn').classList.toggle('dim',!ground);$('help').style.display=ground?'':'none';
  $('setupbtn').style.display=ground?'':'none';$('setupbtn').classList.toggle('need',!!(s.su&&s.su.st==2));
  if(!ground)help(false);
  else if(!helpAsked){helpAsked=true;let seen=null;try{seen=localStorage.getItem('hf150-help')}catch(_){}if(!seen)help(true)}
  $('track').classList.toggle('on',!!s.track);$('tracklbl').textContent=s.track?'Tracking: stop':'Track';
  if(!editing){$('s_alt').value=s.lim.alt;$('s_maxalt').value=s.lim.maxalt;$('s_speed').value=s.lim.speed;
    $('s_leash').value=s.lim.leash;$('s_score').value=s.lim.score;$('s_dist').checked=!!s.lim.dist;$('s_flip').checked=!!s.lim.flip}
  showAi(s);draw(s);check(s);
}
let LBL=[];
const cname=c=>(LBL[c]||('class '+c));
function showAi(s){const a=s.ai;if(!a)return;
  LBL=a.labels||[];
  [0,1,2].forEach(i=>$('ai'+i).classList.toggle('on',a.mode==i));
  $('ai1').classList.toggle('dim',!a.run);$('ai2').classList.toggle('dim',!(a.run&&s.state=='FLYING'));   // still tappable: the quad answers why not
  const head=(a.name||'Your code')+(a.off?'':(a.run?'':' · not running'));
  $('aistat').textContent=a.off?('Switched off: '+a.off):(head+(a.run&&a.status?' · '+a.status:''));
  let w;
  if(a.whyage>=0&&a.whyage<8000&&a.why)w=a.why;
  else if(a.mode==0)w='OFF: your code cannot fly it';
  else{const v=a.want;
    w=a.has?('asks: forward '+v[0].toFixed(2)+', right '+v[1].toFixed(2)+', up '+v[2].toFixed(2)+' m/s, turn '+v[3].toFixed(0)+'°/s'+(a.label?' ('+a.label+')':'')):'asks for nothing: hold still';
    if(a.mode==1)w='DRY RUN: '+w+' · shown, not flown';
    else w='LIVE: '+w+(a.has?(s.aiuse?' · FLOWN':(' · NOT flown: '+(a.held||s.aino||'waiting'))):'');}
  $('aiwant').textContent=w;$('aistat2').textContent=$('aistat').textContent;$('aiwant2').textContent=w;
  $('coderow').style.display=(s.state=='STANDBY'||s.state=='NO_LINK')?'':'none';   // leaving this page in flight would land the quad
  let l=a.logs.map(x=>x[0]).join('\n');
  if(a.slow)l+=(l?'\n':'')+'slow turns of the loop: '+a.slow+' (longest '+(a.loopmax/1000).toFixed(0)+' ms; keep it under 20)';
  if(a.dropped)l+=(l?'\n':'')+'requests thrown away for bad numbers: '+a.dropped;
  $('ailog').textContent=l||'Nothing written yet. drone.log("...") in your code shows up here.';
}
let PIC=null,picSeq=-1,picBusy=0,picPref=3,picAskAt=0,picN=0,vidOn=true;   // picPref: the size; vidOn: wanted at all
const VID=location.protocol+'//'+location.hostname+':'+(location.port?(+location.port+1):81)+'/i';
function picture(s){const p=s.pic;if(!p)return;
  $('piclbl').textContent=p[3]?'No video':(p[0]?'Video on':'Video off');   // sizes: 3 fast = 240 x 240, 1 = 480 x 480, 2 HD = 640 x 480
  $('pic').classList.toggle('on',!!p[0]);$('pic').classList.toggle('off',!p[0]);
  if(p[0]){picPref=p[0];if(document.activeElement!==$('picq'))$('picq').value=p[0]}
  else if(vidOn&&!p[3]&&Date.now()-picAskAt>3000){picAskAt=Date.now();get('/c?a=pic&on='+picPref).catch(()=>{})}
  if(!p[0]){PIC=null;picSeq=-1;return}
  if(!picBusy)nextPic();
}
// One picture after the other: the next is asked for the moment the last is drawn, and the
// quad answers as soon as its camera has a new one. No waiting for the state poll in between.
function nextPic(){if(picBusy||!S||!S.pic||!S.pic[0])return;picBusy=1;const im=new Image();
  im.onload=()=>{PIC=im;picBusy=0;if(S)draw(S);nextPic()};
  im.onerror=()=>{setTimeout(()=>{picBusy=0;nextPic()},400)};
  im.src=VID+'?n='+(picN++)}
// The sizes. The picture is as tall as the space over the bar allows; what is left on each
// side is a zone, and both sticks are the largest circle that fits the tighter of the two.
function size(){const c=$('cv');if(!c.width||!app.clientWidth)return;
  const nar=app.classList.contains('nar'),W=app.clientWidth-PX,H=app.clientHeight-PY-56-8,ar=c.width/c.height,min=nar?178:214;
  let vh=H,vw=vh*ar;const most=W-2*(min+12);if(vw>most){vw=most;vh=vw/ar}
  vw=Math.floor(vw);vh=Math.floor(vh);
  c.style.width=vw+'px';c.style.height=vh+'px';
  const side=Math.floor((W-vw-24)/2);app.style.setProperty('--side',side+'px');
  const gh=$('grid').offsetHeight||66;
  const d=Math.max(96,Math.floor(Math.min(side-12,H-52-58-8,H-52-gh-8-10)));
  document.querySelectorAll('.stick').forEach(st=>{st.style.width=st.style.height=d+'px'});deck()}
// the glowing line at the left: low under the battery figure, stepping up to its right (yellow as
// far as the step, grey beyond it), a faint light under it, and the column chart under its raised part
function deck(){const el=$('deckL'),w=el.clientWidth;if(!w)return;
  const y0=20,y1=52,g=$('gauge').offsetWidth,step=g+44<=w;
  const x1=g+6,x2=x1+24,top=step?('M0,'+y1+' H'+(x1-5)+' C'+(x1+10)+','+y1+' '+(x2-10)+','+y0+' '+(x2+4)+','+y0):('M0,'+y1);
  $('dkg').setAttribute('d',top+' H'+w);
  $('dky').setAttribute('d',step?(top+' H'+Math.min(w,x2+22)):('M0,'+y1+' H'+Math.round(w*.55)));
  $('dkf').setAttribute('d',top+' H'+w+' V'+(y1+60)+' H0 Z');
  const b=$('bars'),room=w-(x2+8);BN=Math.min(6,Math.floor((room+2.5)/7.5));b.style.display=step&&BN>=4?'block':'none';
  b.width=Math.max(1,BN*15-5);b.style.width=(BN*7.5-2.5)+'px';b.style.left=(w-(BN*7.5-2.5))+'px';b.style.top=(y0+9)+'px';bars()}
const seenCls=new Set();
let cw=0,ch=0;
function draw(s){const c=$('cv'),g=c.getContext('2d');
  picture(s);
  if(c.width!=s.img[0]||c.height!=s.img[1]||cw!=app.clientWidth||ch!=app.clientHeight){
    if(c.width!=s.img[0])c.width=s.img[0];if(c.height!=s.img[1])c.height=s.img[1];cw=app.clientWidth;ch=app.clientHeight;size()}
  const W=c.width,H=c.height,u=W/240,k=H/(c.clientHeight||H);
  g.clearRect(0,0,W,H);
  const live=PIC&&s.pic&&s.pic[0];
  // a camera mounted upside down: its picture is drawn turned half round, as its boxes already come
  if(live){try{if(s.lim.flip){g.save();g.translate(W,H);g.rotate(Math.PI);g.drawImage(PIC,0,0,W,H);g.restore()}else g.drawImage(PIC,0,0,W,H)}catch(e){}}
  g.setLineDash([]);g.shadowBlur=0;
  g.strokeStyle=live?'rgba(255,255,255,.28)':'rgba(255,255,255,.10)';g.lineWidth=1*u;
  g.beginPath();g.moveTo(W/2-14*u,H/2);g.lineTo(W/2+14*u,H/2);g.moveTo(W/2,H/2-14*u);g.lineTo(W/2,H/2+14*u);g.stroke();
  if(!live){g.beginPath();for(let i=1;i<4;i++){g.moveTo(W*i/4,0);g.lineTo(W*i/4,H);g.moveTo(0,H*i/4);g.lineTo(W,H*i/4)}g.strokeStyle='rgba(255,255,255,.05)';g.stroke()}
  let best=-1;
  s.det.forEach((d,i)=>{if(!seenCls.has(d[5])){seenCls.add(d[5]);const o=document.createElement('option');o.value=d[5];o.textContent=cname(d[5]);$('cls').appendChild(o)}
    const pick=(s.cls<0||d[5]==s.cls)&&d[4]>=s.lim.score;if(pick&&(best<0||d[4]>s.det[best][4]))best=i});
  const ok=s.visage>=0&&s.visage<=1500,tags=[];
  if(!ok)tags.push(['r',s.viserr>0?'camera refuses · code '+s.viserr:(s.visage<0?'camera: no answer yet':'camera silent '+(s.visage/1000).toFixed(0)+' s')]);
  else{const kc=(s.ai&&s.ai.cls&&s.ai.cls.length)?s.ai.cls.map(c=>cname(c[0])+' '+c[1]+'%').join(', '):'';
    if(kc)tags.push(['y',kc]);
    if(s.ai&&s.ai.vis.poses)tags.push(['y',s.ai.vis.poses+' pose']);
    if(s.track)tags.push([s.tgt?'g':'',s.tgt?'tracking':'no target'])}
  if(s.pic&&!s.pic[0])tags.push(['',s.pic[3]?'this camera board sends no picture':'video off']);
  g.font='600 '+Math.round(10.5*u)+'px CP,sans-serif';g.textBaseline='middle';
  const top=(tags.length?92:72)*k,bot=H-102*k;
  s.det.forEach((d,i)=>{const x=d[0]-d[2]/2,y=d[1]-d[3]/2,on=i==best,col=on?'#E7E43E':'#fff';
    g.setLineDash([]);g.shadowBlur=0;g.strokeStyle=on?'rgba(231,228,62,.95)':'rgba(255,255,255,.6)';g.lineWidth=(on?2.2:1.3)*u;
    const q=Math.min(d[2],d[3])*.2;g.beginPath();
    g.moveTo(x,y+q);g.lineTo(x,y);g.lineTo(x+q,y);g.moveTo(x+d[2]-q,y);g.lineTo(x+d[2],y);g.lineTo(x+d[2],y+q);
    g.moveTo(x+d[2],y+d[3]-q);g.lineTo(x+d[2],y+d[3]);g.lineTo(x+d[2]-q,y+d[3]);g.moveTo(x+q,y+d[3]);g.lineTo(x,y+d[3]);g.lineTo(x,y+d[3]-q);g.stroke();
    const t=cname(d[5]).toUpperCase()+'  '+d[4]+'%',tw=g.measureText(t).width;
    const hx=Math.max(8*u,Math.min(W-8*u,d[0])),hy=Math.max(4*u,Math.min(H-4*u,y)),dir=hx+26*u+tw<W-6*u?1:-1;
    let ly=hy-13*u;if(ly<top)ly=Math.min(bot,Math.max(top,hy+13*u));
    const ex=hx+dir*10*u,tx=hx+dir*22*u;
    g.strokeStyle='rgba(255,255,255,.9)';g.lineWidth=1.1*u;g.setLineDash([3*u,2.5*u]);
    g.beginPath();g.moveTo(hx,hy);g.lineTo(ex,ly);g.lineTo(tx,ly);g.stroke();g.setLineDash([]);
    g.shadowColor='rgba(0,0,0,.85)';g.shadowBlur=5*u;g.fillStyle=col;g.textAlign=dir>0?'left':'right';g.fillText(t,tx+dir*4*u,ly);g.fillText(t,tx+dir*4*u,ly);g.shadowBlur=0;
    g.beginPath();g.arc(hx,hy,3.6*u,0,6.2832);g.fillStyle=on?'#E7E43E':'rgba(190,200,200,.9)';g.fill();g.strokeStyle='#fff';g.lineWidth=1.4*u;g.stroke()});
  $('tag').innerHTML=tags.map(t=>'<span class="'+t[0]+'">'+esc(t[1])+'</span>').join('');
}
let Z=null;
function check(s){const e=$('chk');if(!e)return;
  if(!s.posok){e.textContent='No position from the flight controller yet.';Z=null;return}
  if(!Z)Z={n:s.pos[0],e:s.pos[1],y:s.yaw};
  const a=Z.y*Math.PI/180,dn=s.pos[0]-Z.n,de=s.pos[1]-Z.e;
  const f=dn*Math.cos(a)+de*Math.sin(a),r=-dn*Math.sin(a)+de*Math.cos(a);
  let t=s.yaw-Z.y;while(t>180)t-=360;while(t<-180)t+=360;
  const sg=v=>(v<0?'−':'+')+Math.abs(v).toFixed(2);
  e.textContent='Forward '+sg(f)+' m · right '+sg(r)+' m · turned '+(t<0?'−':'+')+Math.abs(t).toFixed(0)+'° · origin '+(s.origin?'set':'not set');
}
function poll(){get('/s').then(s=>{fails=0;$('lost').style.display='none';show(s)}).catch(()=>{if(++fails>4)$('lost').style.display='flex'})}
setInterval(poll,200);poll();
function sendJog(){cmd('a=jog&f='+jog.f.toFixed(2)+'&r='+jog.r.toFixed(2)+'&u='+jog.u.toFixed(2)+'&t='+jog.t.toFixed(2))}
function jogChanged(){const any=jog.f||jog.r||jog.u||jog.t;
  if(any&&!jogTimer){sendJog();jogTimer=setInterval(sendJog,150)}
  if(!any&&jogTimer){clearInterval(jogTimer);jogTimer=null;sendJog()}}
const dz=v=>{const a=Math.abs(v);return a<0.18?0:Math.sign(v)*(a-0.18)/0.82};
function stick(el,put){const knob=el.querySelector('.knob');let id=null;
  const at=e=>{const r=el.getBoundingClientRect();let dx=e.clientX-(r.left+r.width/2),dy=e.clientY-(r.top+r.height/2);
    if(ROT){const q=dx;dx=dy;dy=-q}
    dx/=SC;dy/=SC;
    const R=el.offsetWidth*0.31;let x=dx/R,y=dy/R;const m=Math.hypot(x,y);if(m>1){x/=m;y/=m}
    knob.style.transform='translate('+(x*R)+'px,'+(y*R)+'px)';put(dz(x),dz(-y));jogChanged()};
  const up=e=>{if(id===null||(e&&e.pointerId!==id))return;id=null;el.classList.remove('on');knob.style.transform='';put(0,0);jogChanged()};
  el.addEventListener('pointerdown',e=>{e.preventDefault();if(id!==null)return;id=e.pointerId;try{el.setPointerCapture(id)}catch(_){ }el.classList.add('on');at(e)});
  el.addEventListener('pointermove',e=>{if(e.pointerId===id)at(e)});
  ['pointerup','pointercancel','lostpointercapture'].forEach(n=>el.addEventListener(n,up));
  return ()=>up(null)}
const upL=stick($('stL'),(x,y)=>{jog.t=x;jog.u=y}),upR=stick($('stR'),(x,y)=>{jog.r=x;jog.f=y});
function still(){upL();upR();jog={f:0,r:0,u:0,t:0};jogChanged()}
addEventListener('blur',still);document.addEventListener('visibilitychange',()=>{if(document.hidden)still()});
const KEY={ArrowUp:['f',1],ArrowDown:['f',-1],ArrowLeft:['r',-1],ArrowRight:['r',1],w:['u',1],s:['u',-1],a:['t',-1],d:['t',1]};
addEventListener('keydown',e=>{if(e.target.tagName=='INPUT'||e.target.tagName=='SELECT')return;if(e.key==' '){still();cmd('a=stop');return}const k=KEY[e.key];if(k&&!e.repeat){jog[k[0]]=k[1];jogChanged()}});
addEventListener('keyup',e=>{const k=KEY[e.key];if(k&&jog[k[0]]==k[1]){jog[k[0]]=0;jogChanged()}});
// The round yellow button in the bar. Standing by it is the take-off: held for 1.2 s, a white
// ring running round it meanwhile. In the air it is Land: one tap. A thumb that is still down
// from the take-off does not land the quad when it lifts: what a touch does is settled when it begins.
const go=$('go'),prc=$('prc');let goRole='',goDown='',holdT=null,holdStart=0;
function goShow(s){goRole=s.state=='STANDBY'?'takeoff':((s.state=='FLYING'||s.state=='STARTING')?'land':'');
  go.disabled=!goRole||(goRole=='takeoff'&&!!s.ready);go.classList.toggle('land',goRole=='land');
  $('golbl').textContent=goRole=='land'?'LAND':(goRole=='takeoff'?(go.disabled?'NOT READY':'TAKE OFF'):(s.state=='LANDING'?'LANDING':''));
  $('goin').textContent=goRole=='land'?'TAP':((goRole=='takeoff'&&!go.disabled)?'HOLD':'')}
function holdEnd(){if(holdT){clearInterval(holdT);holdT=null}prc.style.strokeDashoffset=201}
function holdTick(){const p=(Date.now()-holdStart)/1200;prc.style.strokeDashoffset=201*(1-Math.min(1,p));
  if(p>=1){holdEnd();goDown='';if(S&&S.nosensor)nh(true);else cmd('a=takeoff')}}      // (no flow sensor: the person agrees first)
go.addEventListener('pointerdown',e=>{e.preventDefault();if(go.disabled)return;goDown=goRole;
  if(goRole=='takeoff'){holdStart=Date.now();holdEnd();holdT=setInterval(holdTick,40)}});
['pointerup','pointercancel','pointerleave'].forEach(n=>go.addEventListener(n,()=>{const was=goDown;goDown='';holdEnd();
  if(n=='pointerup'&&was=='land'&&goRole=='land')cmd('a=land');
  if(was=='takeoff'&&Date.now()-holdStart<1200)flash('Keep the yellow button held to take off')}));
$('stop').onclick=()=>{still();cmd('a=stop')};
$('zero').onclick=()=>{Z=null};
$('track').onclick=()=>cmd('a=track&on='+(S&&S.track?0:1)+'&cls='+$('cls').value);
$('cls').onchange=()=>{if(S&&S.track)cmd('a=track&on=1&cls='+$('cls').value)};
[0,1,2].forEach(i=>{$('ai'+i).onclick=()=>cmd('a=ai&m='+i)});
$('pic').onclick=()=>{vidOn=!(S&&S.pic&&S.pic[0]);picAskAt=Date.now();cmd('a=pic&on='+(vidOn?picPref:0))};   // on or off; the size is the organiser's
$('picq').onchange=()=>{picPref=+$('picq').value;if(vidOn){picAskAt=Date.now();cmd('a=pic&on='+picPref)}};
let helpAsked=false;
function help(on){$('howto').style.display=on?'flex':'none'}
// a quad with no flow sensor set up: what flying it means, its trim, and the take-off that says "agreed"
function nh(on){$('nohold').style.display=on?'flex':'none'}
$('nh_go').onclick=()=>{nh(false);cmd('a=takeoff&nh=1')};$('nh_no').onclick=()=>nh(false);
[['tf',1,0],['tb',-1,0],['tl',0,-1],['tr',0,1]].forEach(a=>{$(a[0]).onclick=()=>cmd('a=trim&f='+a[1]+'&r='+a[2])});$('tz').onclick=()=>cmd('a=trim&z=1');
$('distc').onclick=()=>{if(S&&S.nosensor){if(S.state=='STANDBY')nh(true);else flash('Land first, then tap here to trim')}};
$('help').onclick=()=>help(true);
$('gotit').onclick=()=>{help(false);try{localStorage.setItem('hf150-help','1')}catch(_){}};
$('codebtn').onclick=e=>{if(S&&S.state!='STANDBY'&&S.state!='NO_LINK'){e.preventDefault();flash('Land first: leaving this page in the air lands the quad')}};
const kb=$('kill');
kb.onclick=()=>{if(Date.now()-killAt<3000){cmd('a=kill&k=YES');killAt=0;kb.classList.remove('arm');kb.firstChild.innerHTML='MOTORS<br>OFF'}
  else{killAt=Date.now();kb.classList.add('arm');kb.firstChild.innerHTML='TAP AGAIN:<br>IT DROPS';
    setTimeout(()=>{if(Date.now()-killAt>=3000){kb.classList.remove('arm');kb.firstChild.innerHTML='MOTORS<br>OFF'}},3100)}};
const root=document.documentElement;
if(!root.requestFullscreen)$('fullrow').style.display='none';
$('full').onclick=e=>{e.preventDefault();
  if(document.fullscreenElement){document.exitFullscreen();return}
  root.requestFullscreen().then(()=>{try{screen.orientation.lock('landscape').catch(()=>{})}catch(_){}}).catch(()=>{})};
document.addEventListener('fullscreenchange',()=>{$('full').textContent=document.fullscreenElement?'Leave':'Full screen';setTimeout(fit,200)});
$('gear').onclick=()=>$('drawer').classList.add('open');
$('shut').onclick=()=>$('drawer').classList.remove('open');
document.querySelectorAll('#tabs button').forEach(b=>b.onclick=()=>{
  document.querySelectorAll('#tabs button').forEach(x=>x.classList.toggle('on',x==b));
  document.querySelectorAll('.pane').forEach(p=>p.classList.toggle('on',p.id=='p_'+b.dataset.t))});
['s_alt','s_maxalt','s_speed','s_leash','s_score','s_dist','s_flip'].forEach(id=>{const e=$(id);
  e.addEventListener('focus',()=>editing++);e.addEventListener('blur',()=>{editing=Math.max(0,editing-1)});
  e.addEventListener('change',()=>{cmd('a=set&alt='+$('s_alt').value+'&maxalt='+$('s_maxalt').value+'&speed='+$('s_speed').value+
    '&leash='+$('s_leash').value+'&score='+$('s_score').value+'&dist='+($('s_dist').checked?1:0)+'&flip='+($('s_flip').checked?1:0))})});
fit();
</script></body></html>
)HTML";
