# exam-shield 시연 영상 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 실제 프로그램 출력으로 만든 약 2분 40초짜리 1920x1080 시연 영상 MP4 (simplefrom 랜딩 애니메이션 스타일).

**Architecture:** 실제 데이터(이미지·프레임·콘솔 출력)를 `assets/`로 뽑아 두고, `video/index.html`이 시각 t(초)를
받아 화면을 결정적으로 그리는 `window.seek(t)`를 노출한다. `tools/record.js`가 Chrome(CDP)으로 30fps마다 seek → 캡처해서
ffmpeg에 PNG를 흘려 MP4로 만든다.

**Tech Stack:** HTML/CSS/JS(라이브러리 없음), Node 22(CDP over WebSocket, 의존성 없음), Chrome headless, ffmpeg(imageio-ffmpeg 바이너리, scratchpad), zig c++(자산 추출용 C++).

**Spec:** `docs/2026-12-18-demo-video-design.md`

## Global Constraints
- 1920x1080, 30fps, H.264 yuv420p, 총 길이 150~175초 (3분 미만 필수).
- 브랜드색 #2f7d4f, 흰 카드 + 부드러운 그림자, 맑은 고딕. "예시"/"시뮬레이션" 딱지는 연출·시뮬레이션 화면에 반드시.
- 화면 속 모든 수치·이미지는 실제 실행 결과에서 온다. 지어낸 숫자 금지.
- 프레임 교대는 "한계를 측정으로 확인한 시도"로만 표현.
- 저장소(exam-shield, final-submission)는 수정하지 않는다. 산출물은 `exam-shield-video/` 안에만.

## Review Focus
- 점 무늬(2px 노이즈)가 H.264에서 뭉개짐 → 움직임 장면은 점을 3배 이상 확대, CRF ≤ 16. (Task 4 확인 단계)
- 한글 폰트 미적용(대체 글꼴) → 녹화 전 `document.fonts.ready` 대기. (Task 3)
- seek가 이전 상태에 의존해 프레임이 튐 → render(t)는 순수 함수, 뒤로 seek해도 같은 화면. (Task 2 테스트)
- 장면 경계에서 빈 화면 → 경계 시각 ±1프레임이 모두 어떤 장면을 그림. (Task 2 테스트)
- 총 길이가 3분 초과 → 녹화 후 ffprobe로 길이 확인. (Task 4)

---

### Task 1: 실제 자산 추출

**Files:**
- Create: `tools/extract_motion.cpp` (glasses_exam 헤더 사용: `MotionDisplay`로 값 "380" 프레임 90장 → `assets/motion/f_000.bmp`…, 점 4배 확대)
- Create: `tools/extract_assets.sh` (아래 전부 실행)
- Output: `assets/paper/{original,grid,wave,ghost,iso}.png`, `assets/cbt/{A,B,human}.png`, `assets/motion/f_*.bmp`, `assets/logs/{attack,alternate,menu}.txt`

- [ ] **Step 1:** shield.exe(cbt-cpp 빌드)에 표준입력으로 메뉴를 흘려 필터 4종 단독 결과를 저장 (README 예시 파라미터: 격자 3/30, 물결 60/6/7/40, 유령 ghost_text.png/0.25, 등밝기 255/90/90/128).
- [ ] **Step 2:** cbt 7번 메뉴(가짜 글, 50, 타일 켬) 결과 복사.
- [ ] **Step 3:** `extract_motion.cpp`를 `-I../exam-shield-final/glasses_exam/src`로 빌드·실행.
- [ ] **Step 4:** `glasses_exam.exe --attack`, `--alternate`, 메뉴 첫 화면 출력을 `assets/logs/`에 저장.
- [ ] **Step 5 (확인):** 파일 수 확인 — paper 5, cbt 3, motion 90, logs 3. 로그에 "29.0%", "98.7%" 문자열 존재.

### Task 2: 타임라인 엔진 + 장면

**Files:**
- Create: `video/index.html`, `video/style.css`, `video/timeline.js`, `video/scenes.js`
- Test: `tools/test_timeline.js`

**Interfaces:**
- Produces: `window.DURATION: number`, `window.seek(t: number): void`, `window.sceneAt(t: number): string` (장면 id: `problem|paper|alternate|motion|run|outro`)
- 장면 길이(초): problem 20, paper 25, alternate 30, motion 45, run 30, outro 12 → DURATION 162.
- 연출 도구: `typed(text, t, cps=26)`, `fadeUp(el, t, delay)`, 생각 중 점 3개 — HeroDemo와 같은 리듬(글자 38ms, 생각 1.1s, 항목 0.38s 간격).

- [ ] **Step 1: 실패하는 테스트 작성** — `test_timeline.js`가 headless Chrome에서 페이지를 열고 단언:
  `DURATION === 162`; `sceneAt(0)==='problem'`, `sceneAt(20)==='paper'`, `sceneAt(161.9)==='outro'`;
  모든 장면 경계 b에 대해 `seek(b-1/30)`, `seek(b)` 후 보이는 `.scene` 요소가 정확히 1개;
  `seek(100)` 캡처 == `seek(10)` 다음 `seek(100)` 캡처 (바이트 동일).
- [ ] **Step 2:** 실행 → 실패 확인 (`node tools/test_timeline.js` → seek 없음).
- [ ] **Step 3:** 엔진과 6개 장면 구현. motion 장면은 `assets/motion/f_*.bmp`를 시각 기반 인덱스로 표시(실시간 재생 아님), "찰칵" 순간 한 프레임 정지 + 플래시 + "사진 한 장 = 노이즈" 자막. run 장면은 로그 텍스트를 한 줄씩 타이핑하는 터미널 카드.
- [ ] **Step 4:** 테스트 통과 확인.

### Task 3: 녹화기

**Files:**
- Create: `tools/record.js` (사용법: `node tools/record.js out/demo.mp4 [--from s --to s]`)

- [ ] **Step 1:** ffmpeg 준비 (`pip install --target <scratchpad>/ffmpeg imageio-ffmpeg`), 경로 확인.
- [ ] **Step 2:** CDP로 1920x1080 창, `document.fonts.ready` 대기 후 프레임 i마다 `seek(i/30)` → `Page.captureScreenshot(png)` → ffmpeg stdin(`-f image2pipe -r 30 -i - -c:v libx264 -crf 16 -preset slow -pix_fmt yuv420p`).
- [ ] **Step 3 (확인):** `--from 60 --to 65`로 5초 클립 생성, ffprobe 길이 5.0±0.1초.

### Task 4: 전체 렌더 + 검수

- [ ] **Step 1:** 전체 녹화 → `out/exam-shield-demo.mp4`.
- [ ] **Step 2 (확인):** 길이 162±0.5초, 1920x1080, 30fps.
- [ ] **Step 3 (확인):** 장면별 대표 프레임 6장 추출해 눈으로 확인 — 한글 정상, 점 무늬 선명, 수치가 로그와 일치.
- [ ] **Step 4:** 결과물과 대표 프레임 경로를 사용자에게 보고, 폰 촬영 장면을 넣을 자리(motion 장면 끝) 안내.
