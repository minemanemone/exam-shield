# AI 안경 커닝 방지 시험지 (C++ 기말 프로젝트)

세 가지 방식을 순서대로 시도했고, 최종 메인 방식은 **프레임 교대**와 **움직임 글자**이다.

| 폴더 | 내용 | 언어 | 상태 |
|---|---|---|---|
| `exam-shield/` | (선행 시도) 정지 이미지 필터 4종 + OCR 인식률 측정, `cbt/` 프레임 교대 웹 실험 화면 | C++ (CMake), JS | 채택하지 않은 방식 + 웹 프로토타입 |
| `glasses_exam/` | **메인 방식**: 움직임 글자(`MotionDisplay`)와 프레임 교대(`AlternatingDisplay`), 촬영 공격 시뮬레이션, 시험 진행·채점, 문제지 변환 | C++17 (표준 라이브러리만) | 최종 프로그램 |

## 실행 방법

### 1) glasses_exam (최종 프로그램, g++ 필요)
```
cd glasses_exam
make                      # g++ -std=c++17 -O2 -Wall -Wextra
./glasses_exam            # 메뉴 실행
./glasses_exam --attack   # 움직임 글자 촬영 공격 시뮬레이션
./glasses_exam --alternate  # 프레임 교대 시뮬레이션 (메인 방식 1)
./glasses_exam --serve                   # 웹 화면 서버 시작 -> 브라우저에서 http://localhost:8080 (PDF/Word 올리기, 영역 드래그, 변환)
./glasses_exam --import data/samples/문제지.pdf   # PDF/Word 문제지를 불러와 변환 (C++이 직접 읽음)
./glasses_exam --sheet data/sheet.txt   # {{원래값|미끼값}} 표시가 있는 문제지 변환
```
메뉴: 1 시험 응시, 2 문제지 파일(PDF·Word·텍스트) 불러와 변환, 3 촬영 공격 시뮬레이션, 4 노출별 실험, 5 보호 화면 미리보기, 6 프레임 교대 시뮬레이션, 7 프레임 교대 화면 보기, 8 종료, 9 웹 화면으로 문제지 변환(서버).

### 2) exam-shield (정지 이미지 필터, cmake 필요)
```
cd exam-shield
cmake -S . -B build && cmake --build build
./build/shield            # Windows: build\Debug\shield.exe
```
OCR 인식률 평가(5번 메뉴)에는 Tesseract가 필요하다. 없어도 MSE/PSNR 측정은 동작한다.

### 3) 프레임 교대 웹 화면 (브라우저)
`exam-shield/cbt/index.html`을 크롬으로 연다. 설치나 인터넷은 필요 없다. 자동 검사는 `node exam-shield/cbt/test.js` (Windows의 Chrome 경로 기준).

## 코드 출처
- 이미지 입출력: stb (Sean Barrett, Public Domain), `exam-shield/third_party/stb`
- 그 외 코드는 팀이 작성했으며, 개발 중 AI 도구(Claude)의 도움을 받았다. (각 README의 출처 항목 참고)
