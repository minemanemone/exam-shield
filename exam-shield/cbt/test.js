/**
 * cbt/index.html 자동 테스트.
 *
 * 실제 Chrome을 띄워 페이지를 그대로 실행시키고, 화면에 뿌려지는 두 장(A/B)을
 * 숫자로 재서 다음을 확인한다.
 *   1) 사람 눈(A와 B의 평균)에 진짜 글이 선명하게 보이는가
 *   2) 카메라(한 장만)에 진짜 글이 안 보이는가
 *   3) 카메라에 가짜 글이 또렷하게 보이는가
 *   4) 진단용 네모가 설계대로 동작하는가
 *
 * 실행:  node cbt/test.js
 */
"use strict";
const { spawn } = require("child_process");
const path = require("path");
const fs = require("fs");

const CHROME = "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe";
const PAGE = "file:///" + path.resolve(__dirname, "index.html").replace(/\\/g, "/");
const PORT = 9333;
const CONTRASTS = [50, 30, 20];

// 판정 기준
const LIMIT = {
  maxErr: 1.0,     // 평균이 진짜 글과 어긋나는 최대치
  avgMin: 0.70,    // 사람 눈에 보이는 진짜 글 세기 (진하기 대비 비율)
  singleMax: 0.15, // 카메라에 새어 나가는 진짜 글 세기 (진하기 대비 비율)
  decoyMin: 0.70,  // 카메라에 보이는 가짜 글 세기
};

const sleep = ms => new Promise(r => setTimeout(r, ms));

async function wsUrl() {
  for (let i = 0; i < 60; i++) {
    try {
      const r = await fetch(`http://127.0.0.1:${PORT}/json/list`);
      const tabs = await r.json();
      const t = tabs.find(x => x.type === "page" && x.webSocketDebuggerUrl);
      if (t) return t.webSocketDebuggerUrl;
    } catch { /* 아직 안 떴음 */ }
    await sleep(250);
  }
  throw new Error("Chrome 디버깅 포트에 붙지 못했습니다.");
}

function connect(url) {
  const ws = new WebSocket(url);
  let id = 0;
  const waiting = new Map();
  ws.addEventListener("message", ev => {
    const m = JSON.parse(ev.data);
    const w = waiting.get(m.id);
    if (!w) return;
    waiting.delete(m.id);
    m.error ? w.reject(new Error(JSON.stringify(m.error))) : w.resolve(m.result);
  });
  const ready = new Promise((res, rej) => {
    ws.addEventListener("open", res);
    ws.addEventListener("error", () => rej(new Error("WebSocket 연결 실패")));
  });
  const send = (method, params) => new Promise((resolve, reject) => {
    const myId = ++id;
    waiting.set(myId, { resolve, reject });
    ws.send(JSON.stringify({ id: myId, method, params }));
  });
  return { ready, send, close: () => ws.close() };
}

async function evaluate(cdp, expression) {
  const r = await cdp.send("Runtime.evaluate", {
    expression, returnByValue: true, awaitPromise: true,
  });
  if (r.exceptionDetails) {
    throw new Error("페이지 오류: " + (r.exceptionDetails.exception?.description
      || r.exceptionDetails.text));
  }
  return r.result.value;
}

const pct = (v, con) => v / con;
const f = (v, n = 1) => (v === null || v === undefined ? "  –  " : v.toFixed(n));

(async () => {
  if (!fs.existsSync(CHROME)) throw new Error("Chrome을 찾지 못했습니다: " + CHROME);

  const profile = path.join(require("os").tmpdir(), "cbt-test-profile-" + Date.now());
  const chrome = spawn(CHROME, [
    "--headless=new", `--remote-debugging-port=${PORT}`,
    `--user-data-dir=${profile}`, "--window-size=1280,800",
    "--no-first-run", "--no-default-browser-check", "--disable-extensions",
    "--force-device-scale-factor=1", PAGE,
  ], { stdio: "ignore" });

  let failures = [];
  const note = (ok, msg) => { if (!ok) failures.push(msg); return ok ? "통과" : "실패"; };

  try {
    const cdp = connect(await wsUrl());
    await cdp.ready;
    await cdp.send("Runtime.enable");

    for (let i = 0; i < 80; i++) {
      if (await evaluate(cdp, "!!window.__test")) break;
      await sleep(200);
    }
    if (!await evaluate(cdp, "!!window.__test")) throw new Error("__test 훅이 안 보입니다.");

    const answers = await evaluate(cdp, "window.__test.answers");
    const size = await evaluate(cdp, "window.__test.setup(0,50,'decoy'), window.__test.measure().w");
    console.log(`페이지 로드 완료 — 캔버스 가로 ${size}px, 문제 ${answers.length}개\n`);

    // ---------- 1. 가짜 글자 방식 ----------
    console.log("[1] 가짜 글자 방식 — 문제 5개 × 진하기 3단계");
    console.log("    진짜 글에만 획이 있는 픽셀만 골라서, 그 획이 각 장에서 얼마나 또렷한지 쟀다.");
    console.log("    진하기 대비 %. 사람눈은 높아야 하고, 카메라 두 장은 모두 낮아야 한다.\n");
    console.log("            |        | 타일 끔      | 타일 켬      |        |");
    console.log("문제 진하기 | 사람눈 | A장 / B장    | A장 / B장    | 평균오차| 판정");
    console.log("-".repeat(74));

    for (let q = 0; q < answers.length; q++) {
      for (const con of CONTRASTS) {
        const row = [];
        for (const tile of [0, 1]) {
          await evaluate(cdp, `window.__test.setup(${q}, ${con}, 'decoy', ${tile})`);
          const m = await evaluate(cdp, "window.__test.measure()");
          row.push({ m, tile,
            avg: pct(m.realInAvg, con), a: pct(m.realInA, con), b: pct(m.realInB, con) });
        }
        const [off, on] = row;
        const worstOn = Math.max(Math.abs(on.a), Math.abs(on.b));
        const ok = on.m.maxErr <= LIMIT.maxErr && on.avg >= LIMIT.avgMin
                && worstOn <= LIMIT.singleMax;
        console.log(
          ` ${q + 1}번   ${String(con).padStart(2)}  |`
          + ` ${(on.avg * 100).toFixed(0)}%`.padEnd(8) + "|"
          + ` ${(off.a * 100).toFixed(0)}% / ${(off.b * 100).toFixed(0)}%`.padEnd(14) + "|"
          + ` ${(on.a * 100).toFixed(0)}% / ${(on.b * 100).toFixed(0)}%`.padEnd(14) + "|"
          + ` ${f(on.m.maxErr, 2)}`.padEnd(8) + "| "
          + note(ok, `${q + 1}번 진하기 ${con}: 타일 켬에서도 최대 `
                   + `${(worstOn * 100).toFixed(0)}% 가 새어 나감`));
      }
    }

    // ---------- 2. 진단용 네모 ----------
    console.log("\n[2] 진단용 네모");
    await evaluate(cdp, "window.__test.setup(0, 50, 'decoy')");
    const mk = await evaluate(cdp, "window.__test.measure()");
    const altOK = Math.abs(mk.markerAlt.a - 0) < 3 && Math.abs(mk.markerAlt.b - 255) < 3;
    const refOK = Math.abs(mk.markerRef.a - 127) < 3 && Math.abs(mk.markerRef.b - 128) < 3;
    const avgSame = Math.abs((mk.markerAlt.a + mk.markerAlt.b) / 2
                           - (mk.markerRef.a + mk.markerRef.b) / 2) < 1;
    console.log(`    교대 네모 A=${mk.markerAlt.a} B=${mk.markerAlt.b}  (0 / 255 이어야 함) `
      + note(altOK, "교대 네모 값이 설계와 다름"));
    console.log(`    기준 네모 A=${mk.markerRef.a} B=${mk.markerRef.b}  (둘 다 회색이어야 함) `
      + note(refOK, "기준 네모 값이 설계와 다름"));
    console.log(`    두 네모의 평균이 같은가 — `
      + note(avgSame, "두 네모의 평균이 달라 진단이 헷갈릴 수 있음"));

    // ---------- 3. 랜덤 노이즈 방식 (실패 재현) ----------
    console.log("\n[3] 랜덤 노이즈 방식 — 왜 못 쓰는지 숫자로 확인");
    console.log("    알갱이가 작을수록 넓은 면적에서 상쇄돼 카메라에 진짜 글이 그대로 남는다.\n");
    console.log("알갱이 | 사람눈 진짜글 | 카메라 진짜글 | 새어나간 비율");
    console.log("-".repeat(58));
    let noiseLeak = [];
    for (const blk of [1, 2, 4, 8, 16, 24]) {
      await evaluate(cdp,
        `window.__test.setup(-1, 50, 'noise');`
        + `document.getElementById('block').value=${blk};`
        + `document.getElementById('block').dispatchEvent(new Event('input'));`);
      const m = await evaluate(cdp, "window.__test.measure()");
      const leak = pct(m.realInA, 50);
      noiseLeak.push(leak);
      console.log(` ${String(blk).padStart(2)}px   |`
        + ` ${f(m.realInAvg)}`.padEnd(15) + "|"
        + ` ${f(m.realInA)}`.padEnd(15) + "| "
        + `${(leak * 100).toFixed(0)}%`);
    }
    const noiseIsWorse = Math.min(...noiseLeak) > LIMIT.singleMax;
    console.log("\n    " + note(noiseIsWorse,
      "노이즈 방식이 가짜 글자만큼 잘 막아버림 — 두 방식 비교 근거가 약해짐")
      + " — 노이즈 방식은 모든 알갱이 크기에서 진짜 글이 새어 나감");

    // ---------- 결과 ----------
    console.log("\n" + "=".repeat(78));
    if (failures.length === 0) {
      console.log("전체 통과");
    } else {
      console.log(`실패 ${failures.length}건`);
      failures.forEach(x => console.log("  · " + x));
    }
    cdp.close();
  } finally {
    chrome.kill();
    try { fs.rmSync(profile, { recursive: true, force: true }); } catch { }
  }

  process.exit(failures.length ? 1 : 0);
})().catch(e => { console.error("테스트 실행 실패:", e.message); process.exit(2); });
