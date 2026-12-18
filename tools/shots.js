// 장면별 대표 프레임을 PNG로 뽑아 눈으로 검수한다.  node tools/shots.js [out] [t,t,...]
"use strict";
const { launch, pageUrl } = require("./cdp");
const fs = require("fs");
const path = require("path");
const out = process.argv[2] || ".build/shots";
const times = (process.argv[3] || "12,30,62,98,133,155").split(",").map(Number);
(async () => {
  fs.mkdirSync(out, { recursive: true });
  const cdp = await launch(pageUrl("video/index.html"), { port: 9355 });
  await cdp.ready();
  for (const t of times) {
    await cdp.evaluate(`window.seek(${t})`);
    const f = path.join(out, `t${String(t).padStart(5, "0")}_${await cdp.evaluate(`window.sceneAt(${t})`)}.png`);
    fs.writeFileSync(f, await cdp.screenshot());
    console.log("saved", f);
  }
  cdp.close();
})().catch(e => { console.error(e.message); process.exit(1); });
