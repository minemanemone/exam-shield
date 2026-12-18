# 시연 영상 작업 — 이어서 하기 (2026-12-18 중단)

다른 PC에서 이어서 하기 위한 메모. 설계: `docs/2026-12-18-demo-video-design.md`, 계획: `docs/plans/2026-12-18-demo-video.md`.

## 진행 상황

| 작업 | 상태 |
|---|---|
| Task 1 실제 자료 추출 | ✅ 완료 — 보강까지 끝남, `bash tools/check_assets.sh` 통과 |
| Task 2 타임라인 엔진 + 장면 | ✅ 완료 — `tools/test_timeline.js` 통과 |
| Task 3 녹화기 | ✅ 완료 — `tools/record.js` |
| Task 4 전체 렌더 + 검수 | ✅ 완료 — 162.00초 / 1920x1080 / 30fps / 5.7MB |

`bash tools/check_assets.sh`는 이제 통과한다. 자료를 다시 뽑으려면 아래 "자료 다시 뽑기"를 볼 것.

## 내린 결정 (Rulings)
- 영상 저장소는 독립 git 저장소, 브랜치 `demo-video`. GitHub에는 exam-shield 저장소의 `demo-video` 브랜치로 올림.
- shield(stb)는 한글이 든 절대 경로에 저장을 못 해서 `results/` 상대 경로로 저장한 뒤 복사한다.
- 움직임 프레임: `MotionOnly`(--attack 요약의 "권장" 설정), 값 380 / 미끼 120, seed 7, 4배 확대, 90장(30fps × 3초 반복).
- 프레임 교대는 "한계를 측정으로 확인한 시도"로만 보여 준다 (사용자 승인).

## 다른 PC 준비
1. 저장소 3개를 같은 폴더에 나란히 받기:
   ```
   git clone -b demo-video https://github.com/minemanemone/exam-shield.git exam-shield-video
   git clone -b cbt-cpp https://github.com/minemanemone/exam-shield.git exam-shield
   git clone -b final-submission https://github.com/minemanemone/exam-shield.git exam-shield-final
   ```
2. C++ 컴파일러(g++ 또는 Visual Studio), Node 22 이상, Chrome 필요. ffmpeg는 Task 3에서 `pip install imageio-ffmpeg`로 받으면 됨.
3. 빌드:
   - `exam-shield`(cbt-cpp): `cmake -S . -B build && cmake --build build` → shield 실행 파일
   - `exam-shield-final/glasses_exam`: `g++ -std=c++17 -O2 -o glasses_exam src/main.cpp -lws2_32` (Windows는 `-lws2_32` 필수, Makefile엔 빠져 있음)
4. 자료 추출 (경로는 환경변수로):
   ```
   SHIELD=../exam-shield/build/shield.exe CXX=g++ bash tools/extract_assets.sh
   ```
   `assets/motion/`(프레임 90장, 약 100MB)은 용량 때문에 git에 없다. 이 명령으로 다시 만든다.

## 자료 다시 뽑기 (Task 1, 이미 끝남)

```
SHIELD=<shield.exe 경로> REPO=<cbt-cpp 작업 폴더> bash tools/extract_assets.sh
```
마지막에 `tools/make_data.js`가 로그를 파싱해 `assets/data.js`를 만든다. 영상에 나오는 숫자는 전부 이 파일을 거친다 — 화면에 손으로 적은 수치를 두지 말 것.

뽑힌 값 (README 측정표와 일치 확인함):
- PSNR — grid 21.15 / wave 17.94 / ghost 27.20 / iso 4.41 (물결선 진하기는 **60**, 40이 아님)
- CBT 교대 진하기 50·타일 켬 — 사람 눈 90%, 카메라 A 95% / B 85%
- 공격 — 보호 끔 100.0%, 움직임만 29.0%, 우연 25%

**g++ 없는 PC(MSVC만 있을 때)**: `zc()`가 g++ 인자를 쓰므로 실행 파일을 미리 만들고 경로를 넘긴다.
```
cl /std:c++17 /O2 /utf-8 /EHsc /I "<final>/glasses_exam/src" tools/extract_motion.cpp /Fe:.build/extract_motion.exe
MOTION=.build/extract_motion.exe bash tools/extract_assets.sh
```
shield도 cmake 없이 바로 빌드된다:
```
cl /std:c++17 /O2 /utf-8 /EHsc /I include /I third_party/stb src/*.cpp src/cbt/*.cpp src/filters/*.cpp /Fe:build/shield.exe
```
`assets/motion/`(90장, 약 100MB)은 용량 때문에 git에 없다. 위 명령으로 다시 만든다.

## 영상 만들기 (Task 3, 이미 끝남)

```
node tools/record.js                      # 전체 162초 -> out/demo.mp4 (약 10분)
node tools/record.js --from 0 --to 5 --out out/clip.mp4   # 확인용 5초
node tools/shots.js .build/shots "12,30,62,98,133,155"    # 장면별 대표 프레임 PNG
```
실시간 캡처가 아니라 `seek(i/30)` -> 스크린샷을 반복한다. 느리지만(초당 약 8프레임)
끊긴 프레임이 안 생기고 몇 번을 돌려도 같은 영상이 나온다.

ffmpeg는 `pip install imageio-ffmpeg` 로 받은 것을 자동으로 찾는다.
못 찾으면 `FFMPEG=<경로> node tools/record.js`.

주의: `python -I` 는 환경변수를 무시하므로 UTF-8 출력은 `-X utf8` 로 줘야 한다.
안 그러면 경로에 한글이 있을 때 깨져서 ffmpeg를 못 찾는다.

## 남은 일

영상 본편은 끝났다 (`out/exam-shield-demo.mp4`, git에는 올리지 않는다 — `out/`은 무시 목록).
다시 만들려면 `node tools/record.js`.

검수한 것: 길이 162.00초, 1920x1080, 30fps, H.264 yuv420p.
장면별 대표 프레임 6장을 영상에서 직접 뽑아 눈으로 확인했다
(점 무늬와 미세 격자가 H.264에서 뭉개지지 않았다 — 4배 확대 + CRF 16).

**아직 안 한 것**: 폰으로 화면을 실제로 찍는 장면. 직접 촬영해서 motion 장면 뒤에 붙일 것.
붙일 자리는 motion 장면이 끝나는 120초 지점이다.

## 장면 설계 메모 (Task 2용, 총 162초)
공통: 1920×1080, 배경 #f7f8f6, 흰 카드 + 부드러운 그림자, 초록 #2f7d4f, 맑은 고딕. 위쪽에 6단계 진행 점, 아래쪽에 자막 카드.
연출 리듬은 simplefrom HeroDemo와 같게: 타이핑 38ms/글자 → 생각 중 점 1.1초 → 항목 0.38초 간격으로 떠오름.
모든 화면은 `seek(t)`가 t만 보고 그리는 순수 함수(되감아도 같은 화면). 장면 끝 0.5초는 살짝 흐려짐(완전히 0은 아님).
연출 화면에는 "예시", 시뮬레이션 수치에는 "시뮬레이션" 딱지.

1. **problem (20s)**: "AI 안경으로 시험지를 찍으면?" 제목 → 시험 문제 카드 → 뷰파인더 모서리가 조여들고 6초에 찰칵(플래시) →
   초록 말풍선에 "이 문제 풀어줘" 타이핑 → 생각 중 점 → AI 답 카드("3 + 4 × 2 = 11", "정답 ① 11")가 한 줄씩. 자막: 목표 = 사람은 읽고 카메라는 못 읽는 시험지.
2. **paper (25s)**: "1차 시도 — 종이 시험지" 원본 + 필터 카드 4장(실제 이미지, 픽셀 확대) + 각 PSNR(로그 값).
   등밝기는 컬러 vs 흑백(BT.601로 캔버스에서 직접 변환 — CSS grayscale은 가중치가 달라 쓰지 말 것) 나란히: 흑백에서 글자가 사라짐.
   한계 자막: 컬러를 그대로 보는 AI 모델에는 약할 수 있음 → 화면 시험(CBT)으로. (OCR 인식률은 측정 안 했으니 숫자 넣지 말 것)
3. **alternate (30s)**: "2차 시도 — 프레임 교대" A + B → 사람 눈(평균) 카드, 카메라가 A 한 장을 집어 크게.
   막대: 카메라 한 장에 남은 진짜 글 A 95% / B 85%(cbt_table), 시뮬레이션 공격 1/1000초에서 진짜 값 98.7%(alternate.txt).
   결론 자막: A + B = 2 × 진짜 → 진짜 글은 어느 한 장에 반드시 남는다.
4. **motion (45s)**: "최종 — 움직이는 점 글자" 시험 화면 목업(왼쪽 문제 본문에 ㉠, 오른쪽 값 창). 값 창은 실제 프레임 `f_{floor(lt*30)%90}`을 canvas로.
   20~22초 뷰파인더 → 찰칵 → 한 프레임 정지가 "사진" 카드로 날아감: "사진 한 장 = 노이즈".
   막대: 보호 끔 100% / 움직임 29.0% / 우연 25% 기준선 (attack.txt).
5. **run (30s)**: 어두운 터미널 카드에 menu.txt → "3" 입력 → attack.txt 줄이 흘러나옴(실제 출력 그대로). 자막: C++17 표준 라이브러리만 사용.
   ※ "단위 테스트 385개"는 motion-kinematogram 브랜치 얘기라 final-submission 영상에 쓰지 말 것.
6. **outro (12s)**: 한계(영상 분석에는 뚫림, 모든 수치는 시뮬레이션) / 기대 효과(운영 대책과 함께 CBT 부정행위 억제) / "Exam Shield — C++ 기말 프로젝트".

## 남은 계획 (요약)
- Task 3: `tools/record.js` — `cdp.js`로 프레임마다 `seek(i/30)` → 캡처 → ffmpeg(`-c:v libx264 -crf 16 -pix_fmt yuv420p`). 5초 클립으로 먼저 확인.
- Task 4: 전체 렌더 → 길이 162±0.5초, 1920×1080, 30fps 확인 → 장면별 대표 프레임 6장 눈으로 검수.
- 폰으로 화면을 실제로 찍는 장면은 직접 촬영해서 motion 장면 뒤에 붙일 것.

## 엔진 포팅 후 수치 변경 (중요)

`glasses_exam` 의 움직임 엔진에 gh-pages(초기 kinematogram) 의 blockStep·배경 반짝임을
합치면서 `--attack` 의 "움직임만" 수치가 **29.0% -> 30.7%** 로 바뀌었다.

`assets/logs/`, `assets/data.js` 와 완성된 `out/exam-shield-demo.mp4` 는 포팅 **전**에 뽑은
29.0% 기준이고, 서로 일치한다. 영상을 다시 렌더하지 않는 한 그대로 두는 것이 맞다.
자료를 다시 뽑으면(`tools/extract_assets.sh`) 30.7% 가 나오므로, 그때는 영상도 다시 렌더해야
`assets` 와 mp4 의 숫자가 맞는다. `tools/test_data.js` 는 이 둘 중 어느 쪽이든 통과한다.
