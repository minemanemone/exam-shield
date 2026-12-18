// Task 2 테스트: 타임라인이 길이·장면 순서·경계·결정성을 지키는지
"use strict";
const { launch, pageUrl } = require("./cdp");

const SCENES = [["problem", 20], ["paper", 25], ["alternate", 30], ["motion", 45], ["run", 30], ["outro", 12]];
let failures = 0;
const check = (ok, msg) => { console.log((ok ? "  ok   " : "  FAIL ") + msg); if (!ok) failures++; };

(async () => {
  const cdp = await launch(pageUrl("video/index.html"), { port: 9342 });
  try {
    await cdp.ready();

    check(await cdp.evaluate("window.DURATION") === 162, "DURATION === 162");

    // 장면 순서와 경계
    let t = 0;
    for (const [id, len] of SCENES) {
      check(await cdp.evaluate(`window.sceneAt(${t})`) === id, `sceneAt(${t}) === '${id}'`);
      check(await cdp.evaluate(`window.sceneAt(${t + len - 0.05})`) === id, `sceneAt(${(t + len - 0.05).toFixed(2)}) === '${id}'`);
      t += len;
    }

    // 경계 앞뒤 프레임에서 보이는 장면이 정확히 1개
    const visible = "[...document.querySelectorAll('.scene')].filter(e => getComputedStyle(e).visibility !== 'hidden' && +getComputedStyle(e).opacity > 0).length";
    t = 0;
    for (const [, len] of SCENES) {
      for (const at of [t, t + len - 1 / 30]) {
        await cdp.evaluate(`window.seek(${at})`);
        const n = await cdp.evaluate(visible);
        check(n === 1, `t=${at.toFixed(3)} 보이는 장면 1개 (실제 ${n})`);
      }
      t += len;
    }

    // 결정성: 다른 시각을 거쳐 와도 같은 시각은 같은 화면
    for (const probe of [7.3, 60, 100, 150]) {
      await cdp.evaluate(`window.seek(${probe})`);
      const a = await cdp.screenshot();
      await cdp.evaluate("window.seek(3)");
      await cdp.evaluate(`window.seek(${probe})`);
      const b = await cdp.screenshot();
      check(a.equals(b), `seek(${probe}) 결정적 (뒤로 갔다 와도 같은 화면)`);
    }
  } finally {
    cdp.close();
  }
  console.log(failures ? `FAIL: ${failures}건` : "PASS: timeline");
  process.exit(failures ? 1 : 0);
})().catch(e => { console.error("FAIL: " + e.message); process.exit(1); });
