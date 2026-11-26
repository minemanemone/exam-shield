# AI 안경 인식 방해 시험지 생성기

시험지 이미지에 사람 눈엔 거슬리지 않고 문자 인식기는 헷갈리는 무늬를 넣고,
처리 전후 인식률과 가독성 손실을 비교하는 C++ 프로그램.

## 폴더 구조

```
include/            헤더 (.h)
  Image.h           이미지 불러오기/저장, 픽셀 접근
  Filter.h          모든 기법의 공통 부모 (추상 클래스)
  FilterPipeline.h  여러 기법을 순서대로 적용
  Evaluator.h       MSE, PSNR, OCR 인식률 측정
  filters/          기법별 클래스
src/                구현 (.cpp)
third_party/stb/    이미지 입출력 라이브러리 (외부 오픈소스)
samples/            테스트용 시험지 이미지 (test_sample.png)
                    유령 글자용 겹침 이미지 (ghost_text.png)
results/            처리 결과 저장
```

## 빌드 방법

### Visual Studio 2019 이상 (추천)
1. Visual Studio 실행 → "로컬 폴더 열기" → 이 폴더 선택
2. CMakeLists.txt를 자동 인식하면 위쪽 시작 항목에서 `shield.exe` 선택 후 실행
3. 실행 위치가 build 폴더라 경로가 안 맞으면, `samples/...` 대신 전체 경로를 입력

### 명령어 (g++ / MinGW / Mac / Linux)
```
cmake -S . -B build
cmake --build build
./build/shield        (Windows: build\Debug\shield.exe)
```

## OCR 평가 준비 (5번 메뉴용)
- Tesseract 설치: https://github.com/UB-Mannheim/tesseract/wiki (Windows)
- 설치할 때 한국어(Korean) 언어 데이터 체크
- 명령 프롬프트에서 `tesseract --version` 이 나오면 준비 완료

## 구현 현황

| 파일 | 상태 | 담당 |
|---|---|---|
| Image, FilterPipeline, main 메뉴 | 동작함 | |
| WavePatternFilter | 동작함 | |
| GridPatternFilter | 동작함 | |
| GhostOverlayFilter | 동작함 | |
| IsoluminantColorFilter | 동작함 | |
| Evaluator (MSE/PSNR) | 동작함 | |
| Evaluator (OCR, 편집 거리) | TODO | |

main 시작할 때 `selfCheck()`가 MSE/PSNR/격자 계산이 맞는지 자동으로 확인함.
실패하면 콘솔에 `[점검 실패]`가 뜸. 새 기법을 만들면 여기에 확인 한 줄씩 추가하는 걸 추천.

각 TODO 자리에 구현 힌트를 주석으로 적어 둠. 새 기법은 `Filter`를 상속한 클래스를 만들고
main.cpp 메뉴에 한 줄 추가하면 됨.

## 사용한 외부 코드 (출처)
- stb_image.h, stb_image_write.h — Sean Barrett, https://github.com/nothings/stb (Public Domain / MIT)
- 프로젝트 뼈대(폴더 구조, Image/FilterPipeline/메뉴 코드)는 AI 도구(Claude)의 도움을 받아 작성했으며,
  핵심 기법과 평가 로직은 팀원이 직접 구현함
