// assets/logs/*.txt 를 읽어 assets/data.js 를 만든다.
// 영상에 나오는 숫자는 전부 여기를 거친다 — 화면에 손으로 적은 수치가 없도록.
"use strict";
const fs = require("fs");
const path = require("path");

const LOGS = path.join(__dirname, "..", "assets", "logs");
const read = f => fs.readFileSync(path.join(LOGS, f), "utf8").replace(/\r/g, "");
const lines = f => read(f).split("\n");
const num = s => Number(s);

// 로그에서 반드시 찾아야 하는 값. 못 찾으면 조용히 0을 넣지 말고 멈춘다.
function grab(text, re, what) {
  const m = text.match(re);
  if (!m) throw new Error(`${what} 를 로그에서 못 찾음`);
  return m;
}

// --- 1) 공격 시뮬레이션 요약 (attack.txt) ---
const attackTxt = read("attack.txt");
const attack = {
  off:    num(grab(attackTxt, /보호 끔\s*:\s*AI가 실제 값을 읽은 비율\s*([\d.]+)%/, "보호 끔")[1]),
  motion: num(grab(attackTxt, /움직임만\(권장\)\s*:\s*AI가 실제 값을 읽은 비율\s*([\d.]+)%/, "움직임만")[1]),
  chance: num(grab(attackTxt, /우연\s*(\d+)%/, "우연 확률")[1]),
};

// --- 2) 프레임 교대 시뮬레이션 (alternate.txt) ---
// 예: "1/1000   켬       98.7%       1.3%    0.0%       0.00"
const alternate = lines("alternate.txt")
  .map(l => l.match(/^(\d+\/\d+)\s+(끔|켬)\s+([\d.]+)%\s+([\d.]+)%/))
  .filter(Boolean)
  .map(m => ({ exposure: m[1], tiles: m[2] === "켬", real: num(m[3]), fake: num(m[4]) }));
if (!alternate.length) throw new Error("alternate.txt 에서 표를 못 읽음");

// --- 3) CBT 비교표 [1] 가짜 글 교대 (cbt_table.txt) ---
// 예: "  50   |  켬  |   90%   |      95% /  85%        |     -13% /  13%"
const cbtAll = lines("cbt_table.txt");
const stop = cbtAll.findIndex(l => l.includes("[2]"));           // [2] 노이즈 표는 제외
const cbt = cbtAll.slice(0, stop === -1 ? undefined : stop)
  .map(l => l.match(/^\s*(\d+)\s*\|\s*(끔|켬)\s*\|\s*(-?\d+)%\s*\|\s*(-?\d+)%\s*\/\s*(-?\d+)%/))
  .filter(Boolean)
  .map(m => ({ con: num(m[1]), tiles: m[2] === "켬", human: num(m[3]), a: num(m[4]), b: num(m[5]) }));
if (!cbt.length) throw new Error("cbt_table.txt 에서 [1] 표를 못 읽음");

// --- 4) 종이 필터 PSNR (paper.txt) ---
const paper = {};
for (const l of lines("paper.txt")) {
  const m = l.match(/^(\w+) PSNR:\s*([\d.]+)$/);
  if (m) paper[m[1]] = num(m[2]);
}
for (const k of ["grid", "wave", "ghost", "iso"]) {
  if (!(paper[k] > 0)) throw new Error(`paper.txt 에 ${k} PSNR 없음`);
}

// --- 5) 화면에 그대로 띄울 콘솔 줄 ---
const menu = lines("menu.txt").map(l => l.trimEnd()).filter(l => l.trim() !== "");
const attackLines = lines("attack.txt").map(l => l.trimEnd()).filter(l => l.trim() !== "");

const DATA = { attack, alternate, cbt, paper, menu, attackLines };

const out = `// 자동 생성 파일 — tools/make_data.js 가 assets/logs/*.txt 를 읽어 만든다.
// 직접 고치지 말 것. 숫자를 바꾸려면 로그를 다시 뽑고 이 스크립트를 다시 돌릴 것.
(function (root) {
  const DATA = ${JSON.stringify(DATA, null, 2)};
  root.DATA = DATA;
  if (typeof module !== "undefined" && module.exports) module.exports = DATA;
})(typeof window !== "undefined" ? window : globalThis);
`;
const dest = path.join(__dirname, "..", "assets", "data.js");
fs.writeFileSync(dest, out);
console.log(`data.js 생성: 교대 ${alternate.length}행, cbt ${cbt.length}행, PSNR 4개, 메뉴 ${menu.length}줄, 공격 로그 ${attackLines.length}줄`);
