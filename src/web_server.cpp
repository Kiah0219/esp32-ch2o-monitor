#include "web_server.h"
#include "config.h"
#include "ch2o_sensor.h"
#include "power_monitor.h"
#include "oled_ui.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

static WebServer server(80);
static Preferences prefs;
static bool s_apClosed = false;
static unsigned long s_wifiLostMs = 0;

static void getCh2oStyle(bool online, float mgm3, String& status, String& color) {
  if (!online) {
    status = "Offline";
    color = "#94a3b8";
  } else if (mgm3 >= CH2O_HIGH_MGM3) {
    status = "HIGH (!)";
    color = "#ef4444";
  } else if (mgm3 >= CH2O_WARN_MGM3) {
    status = "Warning";
    color = "#f59e0b";
  } else {
    status = "Normal";
    color = "#22c55e";
  }
}

static void handleApiData() {
  float mgm3 = ch2oGetMgM3();
  uint16_t ppb = ch2oGetPpb();
  uint16_t avgPpb = oledGet1hAvgPpb();
  float avgMgm3 = avgPpb / 746.0f;
  float batV = powerReadBatVoltage();
  int batPct = powerCalcBatPercent(batV);
  bool usbIn = powerIsUsbConnected();
  bool online = ch2oIsOnline();

  String status, color;
  getCh2oStyle(online, mgm3, status, color);

  String json = "{\"mgm3\":\"" + String(mgm3, 3) + "\",\"ppb\":" + String(ppb) +
                ",\"avg1h_mgm3\":\"" + String(avgMgm3, 3) + "\",\"avg1h_ppb\":" + String(avgPpb) +
                ",\"status\":\"" + status + "\",\"color\":\"" + color + "\"" +
                ",\"power\":\"" + String(usbIn ? "USB 5V" : "Battery") + "\"" +
                ",\"bat_v\":\"" + String(batV, 2) + "\",\"bat_pct\":" + String(batPct) + "}";
  server.send(200, "application/json", json);
}

static void handleApiHistory() {
  uint8_t h = 1;
  if (server.hasArg("h")) {
    int v = server.arg("h").toInt();
    if (v == 5 || v == 12 || v == 24) h = (uint8_t)v;
  }
  server.send(200, "application/json", oledGetHistoryJson(h));
}

static void handleRoot() {
  float mgm3 = ch2oGetMgM3();
  uint16_t ppb = ch2oGetPpb();
  uint16_t avgPpb = oledGet1hAvgPpb();
  float avgMgm3 = avgPpb / 746.0f;
  float batV = powerReadBatVoltage();
  int batPct = powerCalcBatPercent(batV);
  bool usbIn = powerIsUsbConnected();
  bool online = ch2oIsOnline();

  String status, color;
  getCh2oStyle(online, mgm3, status, color);

  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>CH2O Monitor</title>"
                "<style>*{box-sizing:border-box}"
                "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:radial-gradient(circle at 50% 0%,#1e293b 0%,#090d16 75%);color:#f8fafc;margin:0;padding:18px;min-height:100vh;display:flex;align-items:center;justify-content:center}"
                ".card{background:rgba(30,41,59,.78);backdrop-filter:blur(12px);border:1px solid rgba(148,163,184,.16);border-radius:22px;padding:22px;width:100%;max-width:440px;box-shadow:0 20px 45px rgba(0,0,0,.45)}"
                ".hdr{display:flex;justify-content:space-between;align-items:center;margin-bottom:14px}"
                ".ttl{font-size:15px;font-weight:700;letter-spacing:.3px;color:#e2e8f0}"
                ".badge{display:inline-flex;align-items:center;gap:6px;padding:4px 10px;border-radius:999px;font-size:12px;font-weight:600;background:rgba(15,23,42,.7);border:1px solid rgba(148,163,184,.2)}"
                ".dot{width:7px;height:7px;border-radius:50%;animation:pulse 2s infinite}"
                "@keyframes pulse{0%,100%{opacity:1}50%{opacity:.4}}"
                ".hero{text-align:center;padding:8px 0 12px}"
                ".val{font-size:52px;font-weight:800;line-height:1.05;font-variant-numeric:tabular-nums;letter-spacing:-1px}"
                ".unit{font-size:13px;color:#94a3b8;margin-top:4px}"
                ".gauge{position:relative;height:8px;background:#0f172a;border-radius:999px;margin:14px 0 6px;overflow:hidden;border:1px solid #334155}"
                ".gfill{height:100%;border-radius:999px;background:linear-gradient(90deg,#22c55e 0%,#f59e0b 55%,#ef4444 100%);transition:width .5s}"
                ".gmark{position:absolute;left:50%;top:0;bottom:0;width:2px;background:rgba(248,250,252,.65)}"
                ".grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin:14px 0}"
                ".stat{background:rgba(15,23,42,.65);border:1px solid rgba(148,163,184,.12);border-radius:12px;padding:9px 6px;text-align:center}"
                ".slbl{font-size:11px;color:#64748b;margin-bottom:3px}"
                ".sval{font-size:14px;font-weight:700;color:#e2e8f0;font-variant-numeric:tabular-nums}"
                ".tabs{display:flex;justify-content:space-between;align-items:center;margin:14px 0 8px}"
                ".tgrp{display:flex;gap:6px}"
                ".tab{background:rgba(15,23,42,.7);color:#94a3b8;border:1px solid #334155;border-radius:8px;padding:4px 11px;font-size:12px;cursor:pointer;transition:.15s}"
                ".tab.act{background:#38bdf8;color:#0f172a;border-color:#38bdf8;font-weight:700}"
                ".cwrap{position:relative}"
                "svg{width:100%;height:210px;background:rgba(15,23,42,.75);border-radius:14px;border:1px solid rgba(148,163,184,.14);display:block}"
                ".tip{position:absolute;top:8px;right:10px;background:rgba(15,23,42,.92);border:1px solid #334155;border-radius:8px;padding:4px 8px;font-size:11px;color:#e2e8f0;pointer-events:none;display:none}"
                ".leg{display:flex;justify-content:center;gap:14px;font-size:11px;color:#94a3b8;margin-top:8px}"
                ".ftr{display:flex;justify-content:space-between;align-items:center;margin-top:16px;padding-top:14px;border-top:1px solid rgba(148,163,184,.14);font-size:12px;color:#94a3b8}"
                ".btn{background:rgba(56,189,248,.12);color:#38bdf8;border:1px solid rgba(56,189,248,.3);padding:5px 12px;border-radius:8px;text-decoration:none;font-weight:600;font-size:12px}</style></head><body>"
                "<div class='card'>"
                "<div class='hdr'><div class='ttl'>CH2O Monitor <span style='color:#64748b;font-weight:500;font-size:12px'>V2.1</span></div>"
                "<div class='badge'><span class='dot' id='dot' style='background:" + color + "'></span><span id='st' style='color:" + color + "'>" + status + "</span></div></div>"
                "<div class='hero'><div class='val' id='val' style='color:" + color + "'>" + String(mgm3, 3) + "</div>"
                "<div class='unit'>甲醛浓度 mg/m&sup3; (国标限值 0.080)</div>"
                "<div class='gauge'><div class='gfill' id='gf' style='width:" + String(min(100, (int)(mgm3 / 0.16f * 100))) + "%'></div><div class='gmark'></div></div></div>"
                "<div class='grid'>"
                "<div class='stat'><div class='slbl'>实时 PPB</div><div class='sval' id='ppb'>" + String(ppb) + " ppb</div></div>"
                "<div class='stat'><div class='slbl'>1h 均线</div><div class='sval' id='avg'>" + String(avgMgm3, 3) + "</div></div>"
                "<div class='stat'><div class='slbl'>时段峰值</div><div class='sval' id='pk'>--</div></div></div>"
                "<div class='tabs'><span style='font-size:12px;font-weight:600;color:#cbd5e1'>历史趋势</span>"
                "<div class='tgrp'><button class='tab act' onclick='setH(1,this)'>1h</button>"
                "<button class='tab' onclick='setH(5,this)'>5h</button>"
                "<button class='tab' onclick='setH(12,this)'>12h</button>"
                "<button class='tab' onclick='setH(24,this)'>24h</button></div></div>"
                "<div class='cwrap'><svg id='chart' viewBox='0 0 380 200'></svg><div class='tip' id='tip'></div></div>"
                "<div class='leg'><span><b style='color:#38bdf8'>&#9473;</b> 浓度</span><span><b style='color:#f59e0b'>&#9473;</b> 1h 均线</span><span><b style='color:#ef4444'>- -</b> 0.08 警戒</span></div>"
                "<div class='ftr'><span id='pwr'>" + String(usbIn ? "USB 5V" : "Battery") + " &bull; " + String(batV, 2) + "V (" + String(batPct) + "%)</span>"
                "<a class='btn' href='/wifi'>Wi-Fi 配网</a></div>"
                "</div><script>"
                "let curH=1,lastD=null;"
                "function setH(h,el){curH=h;document.querySelectorAll('.tab').forEach(b=>b.classList.remove('act'));el.classList.add('act');loadHist();}"
                "function loadData(){fetch('/api/data').then(r=>r.json()).then(d=>{"
                "let v=document.getElementById('val');v.textContent=d.mgm3;v.style.color=d.color;"
                "document.getElementById('dot').style.background=d.color;"
                "let s=document.getElementById('st');s.textContent=d.status;s.style.color=d.color;"
                "document.getElementById('gf').style.width=Math.min(100,parseFloat(d.mgm3)/0.16*100).toFixed(1)+'%';"
                "document.getElementById('ppb').textContent=d.ppb+' ppb';"
                "document.getElementById('avg').textContent=d.avg1h_mgm3;"
                "document.getElementById('pwr').innerHTML=d.power+' &bull; '+d.bat_v+'V ('+d.bat_pct+'%)';"
                "}).catch(()=>{});}"
                "function fmtT(ms){let t=new Date(ms);return String(t.getHours()).padStart(2,'0')+':'+String(t.getMinutes()).padStart(2,'0');}"
                "function loadHist(){fetch('/api/history?h='+curH).then(r=>r.json()).then(d=>{"
                "lastD=d;let pts=d.pts||[],ma=d.ma||[],svg=document.getElementById('chart');"
                "if(!pts.length){svg.innerHTML='';document.getElementById('pk').textContent='--';return;}"
                "let mx=Math.max(100,...pts,...ma),W=380,H=200,pL=46,pR=14,pT=18,pB=28,cw=W-pL-pR,ch=H-pT-pB;"
                "let g=`<defs><linearGradient id='ag' x1='0' y1='0' x2='0' y2='1'><stop offset='0%' stop-color='#38bdf8' stop-opacity='0.28'/><stop offset='100%' stop-color='#38bdf8' stop-opacity='0'/></linearGradient></defs>`;"
                "g+=`<text x='${pL-5}' y='11' fill='#94a3b8' font-size='9' text-anchor='end'>mg/m&sup3;</text>`;"
                "for(let i=0;i<=4;i++){"
                "let y=pT+(ch*i)/4,val=((mx*(4-i)/4)/746).toFixed(3);"
                "g+=`<line x1='${pL}' y1='${y.toFixed(1)}' x2='${W-pR}' y2='${y.toFixed(1)}' stroke='#1e293b' stroke-width='1'/>`;"
                "g+=`<line x1='${pL-3}' y1='${y.toFixed(1)}' x2='${pL}' y2='${y.toFixed(1)}' stroke='#475569' stroke-width='1'/>`;"
                "g+=`<text x='${pL-6}' y='${(y+3).toFixed(1)}' fill='#94a3b8' font-size='9' text-anchor='end'>${val}</text>`;"
                "}"
                "g+=`<line x1='${pL}' y1='${pT}' x2='${pL}' y2='${H-pB}' stroke='#475569' stroke-width='1'/>`;"
                "g+=`<line x1='${pL}' y1='${H-pB}' x2='${W-pR}' y2='${H-pB}' stroke='#475569' stroke-width='1'/>`;"
                "let now=Date.now(),totMs=d.h*3600000;"
                "for(let i=0;i<=6;i++){"
                "let x=pL+(cw*i)/6,anc=i==0?'start':(i==6?'end':'middle');"
                "let lbl=i==6?'现在':fmtT(now-totMs*(6-i)/6);"
                "g+=`<line x1='${x.toFixed(1)}' y1='${pT}' x2='${x.toFixed(1)}' y2='${H-pB}' stroke='#1e293b' stroke-dasharray='2,3' stroke-width='1'/>`;"
                "g+=`<line x1='${x.toFixed(1)}' y1='${H-pB}' x2='${x.toFixed(1)}' y2='${H-pB+3}' stroke='#475569' stroke-width='1'/>`;"
                "g+=`<text x='${x.toFixed(1)}' y='${H-8}' fill='#94a3b8' font-size='9' text-anchor='${anc}'>${lbl}</text>`;"
                "}"
                "let wy=pT+ch-(60/mx)*ch;"
                "if(wy>=pT&&wy<=H-pB){g+=`<line x1='${pL}' y1='${wy.toFixed(1)}' x2='${W-pR}' y2='${wy.toFixed(1)}' stroke='#ef4444' stroke-dasharray='4,3' stroke-width='1' opacity='0.75'/>`;"
                "g+=`<text x='${W-pR-2}' y='${(wy-3).toFixed(1)}' fill='#ef4444' font-size='8' text-anchor='end'>0.080</text>`;}"
                "let mkPts=(arr)=>arr.map((p,i)=>{let x=arr.length==1?pL+cw/2:pL+(i/(arr.length-1))*cw;let y=pT+ch-(p/mx)*ch;return [x,y];});"
                "let cPts=mkPts(pts),poly=cPts.map(p=>p[0].toFixed(1)+','+p[1].toFixed(1)).join(' ');"
                "let area=pts.length>1?`<polygon fill='url(#ag)' points='${cPts[0][0].toFixed(1)},${H-pB} ${poly} ${cPts[cPts.length-1][0].toFixed(1)},${H-pB}'/>`:'';"
                "let path=pts.length==1?`<circle cx='${cPts[0][0].toFixed(1)}' cy='${cPts[0][1].toFixed(1)}' r='3.5' fill='#38bdf8'/>`:`<polyline fill='none' stroke='#38bdf8' stroke-width='2' stroke-linejoin='round' stroke-linecap='round' points='${poly}'/>`;"
                "let maPoly=mkPts(ma).map(p=>p[0].toFixed(1)+','+p[1].toFixed(1)).join(' ');"
                "let maPath=ma.length>1?`<polyline fill='none' stroke='#f59e0b' stroke-width='1.8' stroke-linejoin='round' stroke-linecap='round' points='${maPoly}'/>`:'';"
                "svg.innerHTML=g+area+path+maPath;"
                "document.getElementById('pk').textContent=(Math.max(...pts)/746).toFixed(3);"
                "}).catch(()=>{});}"
                "let svgEl=document.getElementById('chart'),tipEl=document.getElementById('tip');"
                "function onMv(e){if(!lastD||!lastD.pts||!lastD.pts.length)return;let r=svgEl.getBoundingClientRect(),cx=(e.touches?e.touches[0].clientX:e.clientX)-r.left;"
                "let x=((cx/r.width)*380-46)/(380-46-14);if(x<0)x=0;if(x>1)x=1;let idx=Math.round(x*(lastD.pts.length-1));"
                "let p=(lastD.pts[idx]/746).toFixed(3),m=((lastD.ma[idx]||0)/746).toFixed(3);"
                "tipEl.style.display='block';tipEl.innerHTML=`浓度: <b>${p}</b> | 均线: <b>${m}</b>`;}"
                "svgEl.addEventListener('mousemove',onMv);svgEl.addEventListener('touchmove',onMv,{passive:true});"
                "svgEl.addEventListener('mouseleave',()=>tipEl.style.display='none');svgEl.addEventListener('touchend',()=>tipEl.style.display='none');"
                "setInterval(loadData,2000);setInterval(loadHist,15000);loadHist();"
                "</script></body></html>";
  server.send(200, "text/html", html);
}

static void handleWifiPage() {
  int n = WiFi.scanNetworks();
  String opts = "";
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    opts += "<option value='" + s + "'>" + s + " (" + String(WiFi.RSSI(i)) + "dBm)</option>";
  }
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>Wi-Fi 配网</title>"
                "<style>body{font-family:system-ui;background:#0f172a;color:#f8fafc;text-align:center;padding:24px}"
                ".card{background:#1e293b;border-radius:16px;padding:24px;max-width:360px;margin:auto}"
                "select,input{width:100%;padding:10px;margin:8px 0;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#f8fafc;box-sizing:border-box}"
                "button{width:100%;padding:10px;margin-top:12px;border-radius:8px;border:0;background:#38bdf8;color:#0f172a;font-weight:700}</style></head><body>"
                "<div class='card'><h3>选择 Wi-Fi (仅支持 2.4G)</h3>"
                "<form method='POST' action='/wifi'>"
                "<select name='ssid'>" + opts + "</select>"
                "<input type='password' name='pass' placeholder='输入 Wi-Fi 密码'>"
                "<button type='submit'>保存并连接</button>"
                "</form></div></body></html>";
  server.send(200, "text/html", html);
}

static void handleWifiSave() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  server.send(200, "text/html", "<html><meta charset='utf-8'><body style='background:#0f172a;color:#f8fafc;text-align:center;padding:40px'><h3>已保存，正在重启连接 " + ssid + "...</h3></body></html>");
  delay(800);
  ESP.restart();
}

void webInit() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);

  prefs.begin("wifi", true);
  String ssid = prefs.getString("ssid", "");
  String pass = prefs.getString("pass", "");
  prefs.end();

  if (ssid.length() > 0) {
    WiFi.begin(ssid.c_str(), pass.c_str());
  } else if (strlen(STA_SSID) > 0 && strcmp(STA_SSID, "你的WiFi名称") != 0) {
    WiFi.begin(STA_SSID, STA_PASS);
  }

  server.on("/", handleRoot);
  server.on("/api/data", handleApiData);
  server.on("/api/history", handleApiHistory);
  server.on("/wifi", HTTP_GET, handleWifiPage);
  server.on("/wifi", HTTP_POST, handleWifiSave);
  server.begin();
}

void webLoop() {
  wl_status_t st = WiFi.status();
  if (st == WL_CONNECTED) {
    s_wifiLostMs = 0;
    if (!s_apClosed) {
      s_apClosed = true;
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org");
      Serial.printf("[WiFi] Connected! IP: %s (AP closed)\n", WiFi.localIP().toString().c_str());
    }
  } else if (s_apClosed) {
    if (s_wifiLostMs == 0) {
      s_wifiLostMs = millis();
    } else if (millis() - s_wifiLostMs >= 30000) {
      s_apClosed = false;
      s_wifiLostMs = 0;
      WiFi.mode(WIFI_AP_STA);
      WiFi.softAP(AP_SSID, AP_PASS);
      Serial.println("[WiFi] Connection lost, AP reopened");
    }
  }
  server.handleClient();
}

void webResetWiFi() {
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.end();
  delay(200);
  ESP.restart();
}
