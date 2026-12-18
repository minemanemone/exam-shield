/* Exam Shield 시연 영상 — 타임라인 엔진과 장면 6개.
 *
 * 규칙 두 가지만 지키면 녹화가 깨지지 않는다.
 *  1) seek(t)는 t만 보고 화면을 완성한다 (이전 상태를 쌓지 않는다). 되감아도 같은 그림.
 *  2) 화면에 나오는 숫자는 전부 window.DATA(= assets/data.js)에서 가져온다. 손으로 적지 않는다.
 */
"use strict";

const D = window.DATA;
const $ = id => document.getElementById(id);

/* ── 작은 도구들 ────────────────────────────────────────── */
const clamp01 = x => (x < 0 ? 0 : x > 1 ? 1 : x);
const ease = x => 1 - Math.pow(1 - clamp01(x), 3);
const px = n => n.toFixed(2) + "px";

// t0에 아래에서 떠오르며 나타난다
function rise(el, lt, t0, dur = 0.5, dy = 18) {
  const p = ease((lt - t0) / dur);
  // 다 떠오른 뒤에는 transform을 지운다. 남겨 두면 합성 레이어가 생겨
  // 같은 시각이라도 거쳐 온 경로에 따라 글자 안티앨리어싱이 미세하게 달라진다.
  el.style.opacity = p >= 1 ? "1" : p.toFixed(4);
  el.style.transform = p >= 1 ? "none" : "translateY(" + px((1 - p) * dy) + ")";
}
// 38ms/글자로 타이핑 (HANDOFF 연출 리듬)
function typeInto(el, text, lt, t0, msPerChar = 38) {
  const n = Math.floor(Math.max(0, lt - t0) * 1000 / msPerChar);
  el.textContent = text.slice(0, Math.min(text.length, n));
  return lt >= t0 + text.length * msPerChar / 1000;
}
// 생각 중 점 1.1초
function thinking(el, lt, t0, dur = 1.1) {
  const on = lt >= t0 && lt < t0 + dur;
  el.style.opacity = on ? "1" : "0";
  el.textContent = on ? "•".repeat(1 + (Math.floor((lt - t0) * 6) % 3)) : "";
}
// 항목이 0.38초 간격으로 하나씩
function stagger(els, lt, t0, gap = 0.38) {
  els.forEach((el, i) => rise(el, lt, t0 + i * gap));
}
function setHTML(el, html) { if (el.__h !== html) { el.innerHTML = html; el.__h = html; } }

/* ── 자료 읽기 (없으면 바로 터뜨려서 조용한 거짓 수치를 막는다) ── */
function need(v, what) { if (v === undefined || v === null) throw new Error(what + " 없음"); return v; }
const CBT50 = need(D.cbt.find(r => r.con === 50 && r.tiles), "cbt 진하기50 타일켬");
const ALT1K = need(D.alternate.find(r => r.exposure === "1/1000" && r.tiles), "교대 1/1000 타일켬");

/* ── 자료 미리 불러오기 ─────────────────────────────────── */
const IMG = {};
const MOTION = [];          // 90장을 표시 크기 캔버스로 미리 그려 둔다 (메모리·속도)
let isoGray = null;         // 등밝기 이미지를 BT.601로 흑백 변환한 캔버스

function loadImg(src) {
  return new Promise((res, rej) => {
    const im = new Image();
    im.onload = () => res(im);
    im.onerror = () => rej(new Error("이미지 실패: " + src));
    im.src = src;
  });
}

async function preload() {
  const paper = ["original", "grid", "wave", "ghost", "iso"];
  const cbt = ["A", "B", "human"];
  await Promise.all([
    ...paper.map(async n => { IMG[n] = await loadImg("../assets/paper/" + n + ".png"); }),
    ...cbt.map(async n => { IMG["cbt" + n] = await loadImg("../assets/cbt/" + n + ".png"); }),
  ]);

  // 등밝기: CSS filter: grayscale()은 가중치가 달라서 쓰지 않고 BT.601로 직접 변환한다.
  const g = document.createElement("canvas");
  g.width = IMG.iso.naturalWidth; g.height = IMG.iso.naturalHeight;
  const gx = g.getContext("2d", { willReadFrequently: true });
  gx.drawImage(IMG.iso, 0, 0);
  const d0 = gx.getImageData(0, 0, g.width, g.height);
  for (let i = 0; i < d0.data.length; i += 4) {
    const y = 0.299 * d0.data[i] + 0.587 * d0.data[i + 1] + 0.114 * d0.data[i + 2];
    d0.data[i] = d0.data[i + 1] = d0.data[i + 2] = y;
  }
  gx.putImageData(d0, 0, 0);
  isoGray = g;

  // 움직임 프레임 90장 (한 번에 다 올리면 무거워서 10장씩 끊어 받는다)
  for (let s = 0; s < 90; s += 10) {
    const part = await Promise.all(
      Array.from({ length: Math.min(10, 90 - s) }, (_, k) =>
        loadImg("../assets/motion/f_" + String(s + k).padStart(3, "0") + ".bmp")));
    for (const im of part) {
      const c = document.createElement("canvas");
      c.width = 456; c.height = 216;
      c.getContext("2d").drawImage(im, 0, 0, 456, 216);
      MOTION.push(c);
    }
  }
}

/* ── 한 번만 만드는 DOM ─────────────────────────────────── */
function bars(host, rows) {
  host.innerHTML = "";
  return rows.map(r => {
    const row = document.createElement("div"); row.className = "bar-row";
    row.innerHTML = '<div class="bar-name">' + r.name + '</div>'
      + '<div class="bar-track"><div class="bar-fill ' + (r.cls || "") + '"></div></div>'
      + '<div class="bar-val"></div>';
    host.appendChild(row);
    return { row, fill: row.querySelector(".bar-fill"), val: row.querySelector(".bar-val"), v: r.v, suffix: r.suffix || "%" };
  });
}
function drawBars(list, lt, t0, gap = 0.38, dur = 0.9) {
  list.forEach((b, i) => {
    rise(b.row, lt, t0 + i * gap, 0.4);
    const p = ease((lt - (t0 + i * gap)) / dur);
    b.fill.style.width = (p * b.v).toFixed(2) + "%";
    b.val.textContent = p > 0.02 ? (p * b.v).toFixed(1) + b.suffix : "";
  });
}
function corners(host) {
  host.innerHTML = "";
  return [[0, 0], [1, 0], [0, 1], [1, 1]].map(([rx, ry]) => {
    const e = document.createElement("i");
    e.className = "vf";
    e.style.borderTopWidth = ry ? "0" : "5px";
    e.style.borderBottomWidth = ry ? "5px" : "0";
    e.style.borderLeftWidth = rx ? "0" : "5px";
    e.style.borderRightWidth = rx ? "5px" : "0";
    host.appendChild(e);
    e.__r = [rx, ry];
    return e;
  });
}
// 사각형(x,y,w,h) 바깥에서 안쪽으로 조여드는 뷰파인더
function drawVF(els, lt, t0, dur, box) {
  const p = ease((lt - t0) / dur);
  const vis = lt >= t0;
  const out = 110 * (1 - p);
  els.forEach(e => {
    const [rx, ry] = e.__r;
    e.style.opacity = vis ? (0.35 + 0.65 * p).toFixed(3) : "0";
    e.style.left = px(box.x + rx * box.w - (rx ? 56 : 0) + (rx ? out : -out));
    e.style.top = px(box.y + ry * box.h - (ry ? 56 : 0) + (ry ? out : -out));
  });
}

/* ── 장면 ①: 문제 ───────────────────────────────────────── */
const pbVF = corners($("pb-vf"));
let pbAns = [];
function initProblem() {
  setHTML($("pb-q"), "문제 1. 3 + 4 &times; 2 의 값은?");
  setHTML($("pb-opts"), "① 11 &nbsp;&nbsp; ② 14 &nbsp;&nbsp; ③ 10 &nbsp;&nbsp; ④ 12");
  setHTML($("pb-ans"), '<div class="l">3 + 4 × 2 = 3 + 8 = <span class="k">11</span></div>'
    + '<div class="l">정답 <span class="k">① 11</span></div>');
  pbAns = [...$("pb-ans").querySelectorAll(".l")];
}
function rProblem(lt) {
  rise($("pb-title"), lt, 0.0, 0.7, 26);
  setHTML($("pb-title"), 'AI 안경으로 시험지를 <em>찍으면?</em>');
  rise($("pb-sub"), lt, 0.5, 0.6);
  $("pb-sub").textContent = "카메라 한 장이면 문제는 그대로 넘어간다";

  rise($("pb-exam"), lt, 1.4, 0.6, 24);
  drawVF(pbVF, lt, 3.0, 2.6, { x: 120, y: 300, w: 760, h: 300 });
  $("pb-vf").style.opacity = lt > 6.6 ? "0" : "1";

  // 6초에 찰칵
  const fl = clamp01(1 - (lt - 6.0) / 0.35);
  $("flash").style.opacity = (lt >= 6.0 && lt < 6.35 ? fl * 0.85 : 0).toFixed(3);

  rise($("pb-bubble"), lt, 6.5, 0.4);
  typeInto($("pb-btext"), "이 문제 풀어줘", lt, 6.7);
  thinking($("pb-think"), lt, 8.6);
  rise($("pb-ans"), lt, 9.9, 0.45);
  stagger(pbAns, lt, 10.1);
}

/* ── 장면 ②: 종이 필터 ──────────────────────────────────── */
const PAPER = [
  { k: "original", nm: "원본", ps: null },
  { k: "grid", nm: "미세 격자", ps: "grid" },
  { k: "wave", nm: "물결선", ps: "wave" },
  { k: "ghost", nm: "유령 글자", ps: "ghost" },
  { k: "iso", nm: "등밝기 색", ps: "iso" },
];
let paCards = [];
function initPaper() {
  const row = $("pa-row"); row.innerHTML = "";
  paCards = PAPER.map(p => {
    const c = document.createElement("div"); c.className = "card pcard";
    c.innerHTML = '<div class="thumb"><img src="../assets/paper/' + p.k + '.png" alt=""></div>'
      + '<div class="nm">' + p.nm + '</div>'
      + '<div class="ps">' + (p.ps ? "PSNR " + D.paper[p.ps].toFixed(2) + " dB" : "기준") + '</div>';
    row.appendChild(c);
    return c;
  });
  setHTML($("pa-isohead"), "등밝기 색 — AI가 흑백으로 바꾸는 순간 "
    + '<span style="color:#2f7d4f">글자가 사라진다</span>');
  const b = $("pa-isobody");
  b.innerHTML = "";
  const f1 = document.createElement("figure");
  f1.innerHTML = '<img src="../assets/paper/iso.png" alt=""><figcaption>사람이 보는 화면 (컬러)</figcaption>';
  const ar = document.createElement("div"); ar.className = "arrow"; ar.textContent = "→";
  const f2 = document.createElement("figure");
  const cap = document.createElement("figcaption"); cap.textContent = "OCR이 보는 화면 (BT.601 흑백)";
  f2.appendChild(isoGray); f2.appendChild(cap);
  b.append(f1, ar, f2);
}
function rPaper(lt) {
  setHTML($("pa-title"), '1차 시도 — <em>종이 시험지</em>');
  rise($("pa-title"), lt, 0.0, 0.7, 26);
  $("pa-sub").textContent = "무늬를 깔아 OCR을 방해한다. 숫자는 실제 측정값(PSNR).";
  rise($("pa-sub"), lt, 0.5, 0.6);
  stagger(paCards, lt, 1.6);
  rise($("pa-iso"), lt, 5.0, 0.6, 22);
}

/* ── 장면 ③: 프레임 교대 ────────────────────────────────── */
const AL = [
  { k: "cbtA", nm: "A 프레임", de: "카메라가 잡는 한 장" },
  { k: "cbtB", nm: "B 프레임", de: "나머지 한 장" },
  { k: "cbthuman", nm: "사람 눈 (A와 B의 평균)", de: "원래 문제가 보인다" },
];
let alCards = [], alBars = [];
function initAlternate() {
  const host = $("al-frames"); host.innerHTML = "";
  alCards = AL.map(a => {
    const c = document.createElement("div"); c.className = "card acard";
    c.innerHTML = '<img src="../assets/cbt/' + a.k.replace("cbt", "") + '.png" alt="">'
      + '<div class="nm">' + a.nm + '</div><div class="de">' + a.de + '</div>';
    host.appendChild(c);
    return c;
  });
  alBars = bars($("al-bars"), [
    { name: "카메라 A 한 장", v: CBT50.a },
    { name: "카메라 B 한 장", v: CBT50.b },
    { name: "정밀 공격 1/1000초", v: ALT1K.real, cls: "warn" },
  ]);
}
function rAlternate(lt) {
  setHTML($("al-title"), '2차 시도 — <em>프레임 교대</em>');
  rise($("al-title"), lt, 0.0, 0.7, 26);
  // 결론은 20초에 한 줄로 바뀐다
  $("al-sub").textContent = lt >= 20
    ? "A + B = 2 × 진짜 → 진짜 글은 어느 한 장에 반드시 남는다"
    : "A와 B를 번갈아 띄운다. 사람은 평균을 보고, 카메라는 한 장만 잡는다.";
  rise($("al-sub"), lt, 0.5, 0.6);
  stagger(alCards, lt, 1.6, 0.5);
  // 카메라가 A를 집는 순간 A만 남기고 나머지를 가라앉힌다
  const pick = clamp01((lt - 6.2) / 0.6);
  alCards[1].style.opacity = (1 - 0.65 * pick).toFixed(3);
  alCards[2].style.opacity = (Math.max(0, ease((lt - 1.6 - 1.0) / 0.5)) * (1 - 0.45 * pick)).toFixed(3);
  drawBars(alBars, lt, 9.0, 0.6);
}

/* ── 장면 ④: 움직이는 점 글자 ───────────────────────────── */
const moVF = corners($("mo-vf"));
let moBars = [];
const MO_SHOT = 52;  // 사진으로 굳을 프레임 번호 (고정값이라 되감아도 같다)
function initMotion() {
  setHTML($("mo-body"),
    '<div>문제 3. 아래 <span class="k">㉠</span>에 표시된 값을 a라고 할 때,</div>'
    + '<div>2a + 3 의 값을 구하시오.</div>'
    + '<div style="margin-top:22px;color:#6b7a72;font-size:24px">'
    + '지문과 보기는 보통 글자다. 정답을 가르는 <span class="k">㉠ 값 하나만</span> 보호한다.</div>');
  $("mo-shotcap").textContent = "사진 한 장 = 노이즈";
  moBars = bars($("mo-bars"), [
    { name: "보호 끔", v: D.attack.off, cls: "mute" },
    { name: "움직이는 점 글자", v: D.attack.motion },
    { name: "우연히 맞을 확률", v: D.attack.chance, cls: "mute" },
  ]);
}
function rMotion(lt) {
  setHTML($("mo-title"), '최종 — <em>움직이는 점 글자</em>');
  rise($("mo-title"), lt, 0.0, 0.7, 26);
  $("mo-sub").textContent = "글자 안쪽 점만 흐른다. 사람은 움직임으로 읽고, 사진 한 장에는 잡음만 남는다.";
  rise($("mo-sub"), lt, 0.5, 0.6);
  rise($("mo-sheet"), lt, 1.4, 0.6, 24);

  // 값 창: 실제로 뽑은 프레임을 30fps로 돌린다 (촬영 순간 이후에는 그 프레임에서 멈춘다)
  const frozen = lt >= 22.0;
  const idx = frozen ? MO_SHOT : Math.floor(lt * 30) % 90;
  const cx = $("mo-canvas").getContext("2d");
  cx.clearRect(0, 0, 456, 216);
  cx.drawImage(MOTION[idx], 0, 0);

  drawVF(moVF, lt, 19.5, 2.3, { x: 640, y: 300, w: 480, h: 240 });
  $("mo-vf").style.opacity = lt > 22.4 ? "0" : "1";
  const fl = clamp01(1 - (lt - 22.0) / 0.35);
  $("flash").style.opacity = (lt >= 22.0 && lt < 22.35 ? fl * 0.85 : 0).toFixed(3);

  // 찍힌 한 장이 사진 카드로 넘어간다
  rise($("mo-photo"), lt, 22.4, 0.5, 26);
  const sx = $("mo-shot").getContext("2d");
  sx.clearRect(0, 0, 304, 144);
  if (lt >= 22.3) sx.drawImage(MOTION[MO_SHOT], 0, 0, 304, 144);

  drawBars(moBars, lt, 27.0, 0.6);
  // 우연 25% 기준선
  if (lt >= 27.0) {
    const track = moBars[1].row.querySelector(".bar-track");
    if (!track.querySelector(".bar-base")) {
      const b = document.createElement("div");
      b.className = "bar-base";
      b.style.left = D.attack.chance + "%";
      track.appendChild(b);
    }
  }
}

/* ── 장면 ⑤: 실제 실행 ──────────────────────────────────── */
function rRun(lt) {
  setHTML($("ru-title"), '실제 실행 — <em>C++17 표준 라이브러리만</em>');
  rise($("ru-title"), lt, 0.0, 0.7, 26);
  $("ru-sub").textContent = "외부 라이브러리 없이 빌드하고 그대로 돌린 출력이다.";
  rise($("ru-sub"), lt, 0.5, 0.6);
  rise($("ru-term"), lt, 1.2, 0.6, 22);

  const out = [];
  // 메뉴가 0.16초 간격으로 한 줄씩
  const nMenu = Math.floor(clamp01((lt - 1.8) / 0.16));
  out.push(...D.menu.slice(0, Math.min(D.menu.length, nMenu)));
  if (lt >= 1.8 + D.menu.length * 0.16) {
    const cmd = "선택: 3";
    const n = Math.floor(Math.max(0, lt - 7.0) * 1000 / 60);
    out.push("", cmd.slice(0, Math.min(cmd.length, n)));
  }
  if (lt >= 8.4) {
    const n = Math.floor((lt - 8.4) / 0.32);
    out.push(...D.attackLines.slice(0, Math.min(D.attackLines.length, n)));
  }
  // 카드 높이(600px)에 23px/1.5 줄간격으로 들어가는 만큼만. 더 넣으면 마지막 줄이 잘린다.
  const shown = out.slice(-15).join("\n");
  if ($("ru-term").__t !== shown) { $("ru-term").textContent = shown; $("ru-term").__t = shown; }
}

/* ── 장면 ⑥: 마무리 ─────────────────────────────────────── */
function initOutro() {
  setHTML($("ou-limit"), '<div class="ou-h">한계</div><div class="ou-l">'
    + '· 영상으로 찍어 여러 장을 합치면 뚫린다<br>'
    + '· 모든 수치는 시뮬레이션 기준이다<br>'
    + '· 깜빡임에 민감한 응시자에게는 쓸 수 없다</div>');
  setHTML($("ou-effect"), '<div class="ou-h">기대 효과</div><div class="ou-l">'
    + '· 사진 한 장으로는 정답을 못 얻는다<br>'
    + '· 여러 번 찍게 만들어 적발 확률을 올린다<br>'
    + '· 운영 대책과 함께 쓰면 CBT 부정행위를 억제한다</div>');
}
function rOutro(lt) {
  rise($("ou-limit"), lt, 0.3, 0.6, 22);
  rise($("ou-effect"), lt, 0.68, 0.6, 22);
  setHTML($("ou-title"), 'Exam Shield');
  rise($("ou-title"), lt, 2.2, 0.8, 26);
  $("ou-sub").textContent = "C++ 기말 프로젝트 — 박지호 · 강민혜 · 손효근";
  rise($("ou-sub"), lt, 2.8, 0.7);
}

/* ── 자막 ───────────────────────────────────────────────── */
const CAPS = {
  problem: [[0, "목표 — <b>사람은 읽고, 카메라는 못 읽는</b> 시험지"],
            [6.4, "AI 안경은 사진 한 장만 보내면 된다"],
            [10.0, "사진이 멀쩡하면 <b>답까지 그대로</b> 나온다"]],
  paper:   [[0, "종이에 무늬를 깔아 OCR을 방해한다"],
            [5.2, "등밝기 색은 <b>흑백으로 바뀌는 순간</b> 글자가 사라진다"],
            [14, "다만 컬러를 그대로 보는 AI에는 약할 수 있다 → <b>화면 시험(CBT)</b>으로"]],
  alternate: [[0, "화면이라면 <b>시간</b>을 쓸 수 있다"],
            [9.0, "측정 결과 <span class='tag sim'>시뮬레이션</span> 카메라 한 장에 진짜 글이 그대로 남았다"],
            [20, "A + B = 2 × 진짜 → <b>진짜 글은 어느 한 장에 반드시 남는다</b>"]],
  motion:  [[0, "글자를 <b>움직임</b>으로만 드러낸다"],
            [22.5, "사진 한 장에는 <b>잡음만</b> 찍힌다"],
            [27.5, "<span class='tag sim'>시뮬레이션</span> 실제 값을 읽은 비율이 우연 수준까지 내려간다"]],
  run:     [[0, "실제로 빌드해서 돌린 출력이다"],
            [8.6, "공격 시뮬레이션 — 문항마다 60번 촬영한 평균"]],
  outro:   [[0, "완전 차단이 아니라 <b>부정행위의 비용을 올리는 것</b>이 목표다"]],
};
function renderCaption(id, lt) {
  const list = CAPS[id];
  let text = list[0][1];
  for (const [t0, s] of list) if (lt >= t0) text = s;
  setHTML($("cap"), text);
  $("cap").parentElement.style.opacity = ease(lt / 0.5).toFixed(3);
}

/* ── 엔진 ───────────────────────────────────────────────── */
const SCENES = [
  { id: "problem",   len: 20, el: "s-problem",   render: rProblem },
  { id: "paper",     len: 25, el: "s-paper",     render: rPaper },
  { id: "alternate", len: 30, el: "s-alternate", render: rAlternate },
  { id: "motion",    len: 45, el: "s-motion",    render: rMotion },
  { id: "run",       len: 30, el: "s-run",       render: rRun },
  { id: "outro",     len: 12, el: "s-outro",     render: rOutro },
];
const STARTS = [];
let acc = 0;
for (const s of SCENES) { STARTS.push(acc); acc += s.len; }
const DURATION = acc;

function indexAt(t) {
  const x = Math.max(0, Math.min(DURATION - 1e-9, t));
  let i = 0;
  for (let k = SCENES.length - 1; k >= 0; k--) if (x >= STARTS[k]) { i = k; break; }
  return i;
}
function sceneAt(t) { return SCENES[indexAt(t)].id; }

function initDots() {
  const h = $("dots"); h.innerHTML = "";
  SCENES.forEach(() => h.appendChild(document.createElement("i")));
}
function renderDots(i) {
  [...$("dots").children].forEach((e, k) => { e.className = k === i ? "on" : k < i ? "done" : ""; });
}

function seek(t) {
  const i = indexAt(t);
  const sc = SCENES[i];
  const lt = Math.max(0, Math.min(sc.len, t - STARTS[i]));
  // 장면 끝 0.5초는 살짝 흐려진다 (완전히 0으로는 안 간다 — 보이는 장면은 늘 1개)
  const tail = sc.len - 0.5;
  const fade = lt > tail ? 1 - 0.6 * clamp01((lt - tail) / 0.5) : 1;

  SCENES.forEach((s, k) => {
    const el = $(s.el);
    const on = k === i;
    el.style.visibility = on ? "visible" : "hidden";
    el.style.opacity = on ? fade.toFixed(4) : "0";
  });
  $("flash").style.opacity = "0";   // 장면마다 다시 계산하므로 먼저 꺼 둔다
  sc.render(lt);
  renderDots(i);
  renderCaption(sc.id, lt);
}

window.DURATION = DURATION;
window.sceneAt = sceneAt;
window.seek = seek;

(async () => {
  await preload();
  if (document.fonts && document.fonts.ready) await document.fonts.ready;
  initDots(); initProblem(); initPaper(); initAlternate(); initMotion(); initOutro();
  seek(0);
  window.__ready = true;
})().catch(e => {
  document.body.innerHTML = '<pre style="padding:60px;font-size:28px;color:#b03a3a">'
    + "준비 실패: " + e.message + "</pre>";
});
