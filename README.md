# AI 안경 커닝 방지 시험지 (C++ 기말 프로젝트)

AI 안경(카메라+문자 인식)으로 시험지를 찍어 답을 알아내는 부정행위를 막는 프로젝트.
세 가지 방식을 순서대로 시도했고, 최종 메인 방식은 **프레임 교대**와 **움직임 글자**이다.

| 폴더 | 내용 | 언어 / 빌드 | 상태 |
|---|---|---|---|
| `glasses_exam/` | **메인 방식**: 움직임 글자(`MotionDisplay`)·프레임 교대(`AlternatingDisplay`), 촬영 공격 시뮬레이션, 시험 진행·채점, 문제지 변환 | C++17 (표준 라이브러리만), Makefile | 최종 프로그램 |
| `exam-shield/` | (선행 시도) 정지 이미지 필터 4종 + OCR 인식률 측정, CBT 프레임 교대 C++ 모듈(7·8번 메뉴)과 웹 실험 화면 | C++17, CMake | 채택하지 않은 방식 + 프로토타입 |
| `video/`, `tools/`, `assets/` | 시연 영상 제작용 도구와 자료 (프로그램을 실제로 돌려 뽑은 수치·이미지) | JS / Bash | 보조 |

제출용 소스 코드는 `glasses_exam/` 과 `exam-shield/` 두 폴더다. 나머지는 영상·문서 작업물이다.

---

## 가장 쉬운 방법 (Windows)

**`build.bat` 을 더블클릭**하면 끝이다. Visual Studio 를 알아서 찾아 두 프로그램을 모두
빌드하고 자체 점검까지 돌린 뒤, 실행 방법을 창에 띄워 준다. 개발자 명령 프롬프트를 따로
열 필요가 없다. (cmd 에서 칠 때는 `.\build.bat`)

아래는 직접 명령을 칠 때의 방법이다.

---

## 준비: 컴파일러

| 환경 | 필요한 것 |
|---|---|
| **Windows (Visual Studio)** | Visual Studio 2022 (C++ 데스크톱 개발). 시작 메뉴에서 **`x64 Native Tools Command Prompt for VS 2022`** 를 열고 그 창에서 아래 명령을 친다. 일반 cmd/PowerShell 에서는 `cl`, `cmake` 가 잡히지 않는다 |
| Windows (MinGW) / Linux / macOS | `g++` (C++17), `make`, `cmake` |

Windows 의 명령 프롬프트에서는 실행 파일 앞에 **`.\`** 를 붙여야 한다 (`.\glasses_exam.exe`).
`make` 는 Visual Studio 에 들어 있지 않으므로, Windows 에서는 아래 `cl` 한 줄을 쓴다.

---

## 1) glasses_exam — 최종 프로그램

**Windows (Visual Studio)** — `x64 Native Tools Command Prompt for VS 2022` 에서:

```
cd glasses_exam
cl /std:c++17 /utf-8 /EHsc /O2 /Fe:glasses_exam.exe src\main.cpp ws2_32.lib

.\glasses_exam.exe              메뉴 실행
.\glasses_exam.exe --attack     움직임 글자 촬영 공격 시뮬레이션
.\glasses_exam.exe --alternate  프레임 교대 시뮬레이션 (메인 방식 1)
.\glasses_exam.exe --serve      웹 화면 서버 -> http://localhost:8080
```

**g++ 환경 (MinGW / Linux / macOS)**:

```
cd glasses_exam
make                        # g++ -std=c++17 -O2 -Wall -Wextra (Windows는 -lws2_32 자동 링크)
./glasses_exam              # 메뉴 실행
./glasses_exam --attack     # 움직임 글자 촬영 공격 시뮬레이션
./glasses_exam --alternate  # 프레임 교대 시뮬레이션 (메인 방식 1)
./glasses_exam --serve      # 웹 화면 서버 -> http://localhost:8080 (PDF/Word 올리기, 영역 드래그, 변환)
```

문제지 변환 (양쪽 공통, 실행 파일 이름만 다름):

```
--import data/samples/문제지.pdf   # PDF/Word 문제지를 C++이 직접 읽어 변환
--sheet data/sheet.txt             # {{원래값|미끼값}} 표시가 있는 문제지 변환
```

메뉴: 1 시험 응시 · 2 문제지 파일(PDF·Word·텍스트) 불러와 변환 · 3 촬영 공격 시뮬레이션 ·
4 노출별 실험 · 5 보호 화면 미리보기 · 6 프레임 교대 시뮬레이션 · 7 프레임 교대 화면 보기 ·
8 종료 · 9 웹 화면으로 문제지 변환(서버)

`src/` 는 `main.cpp` 하나만 컴파일하면 되는 헤더 구성이다. `tools/` 는 실험할 때 쓴
일회성 측정 프로그램들로, 본 프로그램 빌드에는 필요 없다.

자체 점검 (tests/test_display.cpp — 움직임 엔진 13개 항목):

```
cl /std:c++17 /utf-8 /EHsc /O2 /I src /Fe:run_tests.exe tests\test_display.cpp   # Windows
.\run_tests.exe

make test        # g++ 환경
```

### 움직임 엔진 설정 (`DisplayConfig`, `src/display.h`)

| 항목 | 기본값 | 뜻 |
|---|---|---|
| `blockStep` | `true` | 점 한 칸 단위로만 이동. 끄면 안팎의 격자 위상이 어긋나 사진 한 장으로 글자가 샌다 |
| `background` | `Static` | 배경 점의 움직임. `Static` 정지 / `Twinkle` 반짝임 / `Opposite` 반대 방향 이동 |
| `soft` | `false` | 점 번짐. 경계 이음새로 글자가 새서 설계상 금지 |
| `speed` | `40` px/s | 40을 넘으면 사진 한 장 번짐 분석에 약해진다 |

`Twinkle`(배경 반짝임)은 배경 점을 한 칸 흐를 때마다 새로 뽑아 안팎의 시간 통계를 같게
만든다. 여러 장 평균·프레임 차분·번짐 공격이 막히고, 남는 단서는 '안쪽의 일관된 아래 방향
움직임'뿐이다. 대신 깜빡임이 눈에 거슬릴 수 있어 기본값은 `Static` 이다.

`cfg.validate()` 는 이 규칙을 어긴 설정에 경고 문자열을 돌려준다 (비교 실험에서는 경고가
나오는 것이 정상).

## 2) exam-shield — 정지 이미지 필터 + CBT 프레임 교대

```
cd exam-shield
cmake -S . -B build
cmake --build build

.\build\Debug\shield.exe   # Windows (Visual Studio)
./build/shield              # g++ 환경
```

필터 4종(미세 격자·물결선·유령 글자·등밝기 색)과 MSE/PSNR 측정, CBT 프레임 교대(7·8번 메뉴).
OCR 인식률 평가(5번 메뉴)에는 Tesseract가 필요하고, 없어도 MSE/PSNR 측정은 동작한다.
자세한 내용은 [`exam-shield/README.md`](exam-shield/README.md).

## 3) 프레임 교대 웹 화면 (브라우저)

`exam-shield/cbt/index.html` 을 크롬으로 연다. 설치나 인터넷은 필요 없다.
자동 검사는 `node exam-shield/cbt/test.js`.

## 4) 시연 영상

완성본: `out/exam-shield-demo.mp4`.
재생성 방법과 PC별 경로 설정은 [`HANDOFF.md`](HANDOFF.md), 설계는 [`video/docs/`](video/docs/).

---

## 코드 출처
- 이미지 입출력: stb (Sean Barrett, Public Domain) — `exam-shield/third_party/stb`
- PDF 미리보기(웹 도구): pdf.js (Mozilla, Apache-2.0) — `glasses_exam/web/lib`, `glasses_exam/tools/lib`
- 그 외 코드는 팀이 작성했으며, 개발 중 AI 도구(Claude)의 도움을 받았다. (각 README의 출처 항목 참고)
