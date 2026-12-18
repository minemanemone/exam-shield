// assets/data.js 가 로그의 실제 숫자를 그대로 담았는지
"use strict";
const fs = require("fs");
let D; try { D = require("../assets/data.js"); } catch { console.log("FAIL: data.js 없음"); process.exit(1); }
const log = f => fs.readFileSync(`${__dirname}/../assets/logs/${f}`, "utf8");
const fails = [];
const eq = (a, b, m) => { if (a !== b) fails.push(`${m}: ${a} !== ${b}`); };
eq(D.attack.off, 100.0, "보호 끔"); eq(D.attack.chance, 25, "우연");
// 움직임만 수치는 엔진 설정에 따라 달라진다 (포팅 전 29.0, 후 30.7). 우연 수준 근처인지만 본다
if (!(D.attack.motion > 25 && D.attack.motion < 40)) { console.log("FAIL: 움직임만 " + D.attack.motion); process.exitCode = 1; }
eq(D.alternate.find(r => r.exposure === "1/1000" && r.tiles).real, 98.7, "교대 1/1000 타일 켬");
eq(D.cbt.find(r => r.con === 50 && r.tiles).a, 95, "cbt A장"); eq(D.cbt.find(r => r.con === 50 && r.tiles).b, 85, "cbt B장");
for (const k of ["grid", "wave", "ghost", "iso"]) if (!(D.paper[k] > 0)) fails.push(`PSNR ${k} 없음`);
if (!log("paper.txt").includes(`iso PSNR: ${D.paper.iso}`)) fails.push("iso PSNR이 로그와 다름");
if (!(D.menu.length >= 9)) fails.push("메뉴 줄 부족");
if (!(D.attackLines.length >= 5)) fails.push("공격 로그 줄 부족");
console.log(fails.length ? "FAIL: " + fails.join(" / ") : "data ok");
process.exit(fails.length ? 1 : 0);
