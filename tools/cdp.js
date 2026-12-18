// Chrome을 headless로 띄우고 DevTools 프로토콜로 조종하는 최소 도구 (의존성 없음, Node 22 내장 WebSocket 사용)
"use strict";
const { spawn } = require("child_process");
const fs = require("fs");
const os = require("os");
const path = require("path");

const CHROME = "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe";
const sleep = ms => new Promise(r => setTimeout(r, ms));

async function launch(url, { width = 1920, height = 1080, port = 9341 } = {}) {
  const profile = fs.mkdtempSync(path.join(os.tmpdir(), "video-cdp-"));
  const proc = spawn(CHROME, [
    "--headless=new", `--remote-debugging-port=${port}`, `--user-data-dir=${profile}`,
    `--window-size=${width},${height}`, "--force-device-scale-factor=1", "--hide-scrollbars",
    "--no-first-run", "--disable-extensions", "--allow-file-access-from-files",
    // 프레임마다 같은 그림이 나오게 한다. 이게 없으면 같은 DOM이라도 타일을 재사용하면서
    // 둥근 모서리의 경계 픽셀이 회차마다 몇 개씩 달라진다 (녹화가 미세하게 떨린다).
    "--disable-gpu", "--disable-gpu-rasterization", "--disable-partial-raster",
    "--disable-lcd-text", "--force-color-profile=srgb", "--disable-skia-runtime-opts",
    url,
  ], { stdio: "ignore" });

  let wsUrl = null;
  for (let i = 0; i < 80 && !wsUrl; i++) {
    try {
      const tabs = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
      const t = tabs.find(x => x.type === "page" && x.webSocketDebuggerUrl);
      if (t) wsUrl = t.webSocketDebuggerUrl;
    } catch { /* 아직 안 뜸 */ }
    if (!wsUrl) await sleep(250);
  }
  if (!wsUrl) { proc.kill(); throw new Error("Chrome 디버깅 포트에 붙지 못함"); }

  const ws = new WebSocket(wsUrl);
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = () => rej(new Error("WebSocket 실패")); });
  let id = 0;
  const waiting = new Map();
  ws.onmessage = ev => {
    const m = JSON.parse(ev.data);
    const w = waiting.get(m.id);
    if (!w) return;
    waiting.delete(m.id);
    m.error ? w.reject(new Error(JSON.stringify(m.error))) : w.resolve(m.result);
  };
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    const myId = ++id;
    waiting.set(myId, { resolve, reject });
    ws.send(JSON.stringify({ id: myId, method, params }));
  });

  await send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 1, mobile: false });

  const evaluate = async expression => {
    const r = await send("Runtime.evaluate", { expression, returnByValue: true, awaitPromise: true });
    if (r.exceptionDetails)
      throw new Error("페이지 오류: " + (r.exceptionDetails.exception?.description || r.exceptionDetails.text));
    return r.result.value;
  };
  const screenshot = async () =>
    Buffer.from((await send("Page.captureScreenshot", { format: "png" })).data, "base64");

  // 페이지가 seek를 노출하고 글꼴·이미지 로딩이 끝날 때까지 기다림
  const ready = async () => {
    for (let i = 0; i < 100; i++) {
      if (await evaluate("typeof window.seek === 'function' && window.__ready === true").catch(() => false)) return;
      await sleep(200);
    }
    throw new Error("페이지가 준비되지 않음 (window.seek / __ready)");
  };

  const close = () => {
    try { ws.close(); } catch { }
    proc.kill();
    try { fs.rmSync(profile, { recursive: true, force: true }); } catch { }
  };
  return { send, evaluate, screenshot, ready, close };
}

const pageUrl = rel => "file:///" + path.resolve(__dirname, "..", rel).replace(/\\/g, "/");

module.exports = { launch, pageUrl, sleep };
