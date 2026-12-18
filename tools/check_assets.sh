#!/usr/bin/env bash
# Task 1 검사: 영상에 쓸 실제 자료가 모두 있고, 로그에 핵심 수치가 들어 있는지
cd "$(dirname "$0")/.." || exit 2
fail=0
need() { [ "$(ls $1 2>/dev/null | wc -l)" -eq "$2" ] || { echo "FAIL: $1 기대 $2개, 실제 $(ls $1 2>/dev/null | wc -l)개"; fail=1; }; }
has() { grep -q "$2" "$1" 2>/dev/null || { echo "FAIL: $1 에 '$2' 없음"; fail=1; }; }
need "assets/paper/*.png" 5
need "assets/cbt/*.png" 3
need "assets/motion/f_*.bmp" 90
need "assets/logs/*.txt" 5
has assets/logs/attack.txt "움직임만(권장)"
has assets/logs/alternate.txt "98.7%"
has assets/logs/menu.txt "AI 안경 방지 시험 시스템"
has assets/logs/paper.txt "grid PSNR"
has assets/logs/paper.txt "iso PSNR"
has assets/logs/cbt_table.txt "가짜 글 교대"
node -e "require('./assets/data.js')" 2>/dev/null || { echo "FAIL: assets/data.js 없음/오류"; fail=1; }
node tools/test_data.js || fail=1
[ $fail -eq 0 ] && echo "PASS: assets complete"
exit $fail
