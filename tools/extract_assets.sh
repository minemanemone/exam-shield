#!/usr/bin/env bash
# 영상에 쓸 실제 자료를 각 프로그램을 실제로 돌려서 뽑는다.
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
# PC마다 다른 경로는 환경변수로 바꿀 수 있다 (HANDOFF.md 참고)
SCR="${SCR:-$ROOT/.build}"                                  # 임시 빌드 폴더
SHIELD="${SHIELD:-$SCR/shield.exe}"                         # exam-shield cbt-cpp 브랜치 빌드 결과
REPO="${REPO:-$ROOT/../exam-shield}"                        # cbt-cpp 브랜치 작업 폴더 (samples/ 가 있는 곳)
FINAL="${FINAL:-$ROOT/../exam-shield-final/glasses_exam}"   # final-submission 브랜치의 glasses_exam 폴더
mkdir -p "$SCR"
# C++ 컴파일러: CXX가 있으면 그것(g++ 등), 없으면 ZIG 경로의 zig c++
zc() { if [ -n "$CXX" ]; then "$CXX" "$@"; else python -I -c "import sys; sys.path.insert(0, r'$ZIG'); import runpy; sys.argv=['zig','c++']+sys.argv[1:]; runpy.run_module('ziglang', run_name='__main__')" "$@"; fi; }
mkdir -p assets/paper assets/cbt assets/motion assets/logs

# 1) 종이 필터: 원본 + 필터 4종 단독 (README 측정표와 같은 파라미터)
cd "$REPO"
mkdir -p results
cp samples/test_sample.png "$ROOT/assets/paper/original.png"
: > "$ROOT/assets/logs/paper.txt"
# shield(stb)는 한글 절대 경로에 저장을 못 해서 results/ 상대 경로로 저장한 뒤 복사
# 5번 메뉴까지 돌려 PSNR도 같은 실행에서 뽑는다
run() {
  printf "1\nsamples/test_sample.png\n2\n%b4\nresults/v_%s.png\n5\n\n0\n" "$1" "$2" \
    | timeout 120 "$SHIELD" 2>&1 \
    | awk -v n="$2" '/^PSNR:/ { printf "%s PSNR: %.2f\n", n, $2; exit }' \
    >> "$ROOT/assets/logs/paper.txt"
  cp "results/v_$2.png" "$ROOT/assets/paper/$2.png"
}
run "2\n3\n30\n"                          grid
run "1\n60\n6\n7\n60\n"                   wave
run "3\nsamples/ghost_text.png\n0.25\n"   ghost
run "4\n255\n90\n90\n128\n"               iso

# 2) 프레임 교대 (cbt-cpp 7번 메뉴: 가짜 글, 진하기 50, 타일 켬)
printf "1\nsamples/cbt_real.png\n7\n1\n50\n\n1\n0\n" | timeout 120 "$SHIELD" >/dev/null 2>&1
cp results/cbt_A.png     "$ROOT/assets/cbt/A.png"
cp results/cbt_B.png     "$ROOT/assets/cbt/B.png"
cp results/cbt_human.png "$ROOT/assets/cbt/human.png"

# 2b) 프레임 교대 비교표 (8번 메뉴) — 영상 3장면의 막대 수치 출처
printf "1\nsamples/cbt_real.png\n8\n\n0\n" | timeout 600 "$SHIELD" 2>&1 \
  | sed -n '/\[1\] 가짜 글 교대/,/^현재 이미지:/p' | sed '$d' \
  > "$ROOT/assets/logs/cbt_table.txt"

# 3) 움직임 글자 프레임 (실제 MotionDisplay)
cd "$ROOT"
# 이미 빌드해 둔 실행 파일이 있으면 그걸 쓴다 (MSVC처럼 g++ 인자가 안 맞는 환경용)
MOTION="${MOTION:-$SCR/extract_motion.exe}"
[ -x "$MOTION" ] || zc -std=c++17 -O2 -I"$FINAL/src" -o "$MOTION" tools/extract_motion.cpp
"$MOTION" assets/motion

# 4) 실제 콘솔 출력
cd "$FINAL"
./glasses_exam.exe --attack    > "$ROOT/assets/logs/attack.txt" 2>&1
./glasses_exam.exe --alternate > "$ROOT/assets/logs/alternate.txt" 2>&1
printf "8\n" | ./glasses_exam.exe > "$ROOT/assets/logs/menu.txt" 2>&1 || true

# 5) 로그를 숫자로 바꿔 assets/data.js 생성
cd "$ROOT"
node tools/make_data.js
echo "extract done"
