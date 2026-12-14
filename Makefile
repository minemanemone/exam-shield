# AI 안경 커닝 방지 시험지 변환기
#   make          빌드 (exam_guard)
#   make test     단위 테스트 + 원문 삭제 검사 테스트
#   make results  공격 시뮬레이션·노출표·설계비교 실행 → results/
#   make demo     예시 시트 변환 + 미리보기 → out/
#   make clean
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pedantic

ifeq ($(OS),Windows_NT)
EXE := .exe
RM_F := del /Q /F
else
EXE :=
RM_F := rm -f
endif

HEADERS := $(wildcard src/*.h)
APP     := exam_guard$(EXE)
TEST    := tests/run_tests$(EXE)

all: $(APP)

$(APP): src/main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp

$(TEST): tests/test_main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -Isrc -o $@ tests/test_main.cpp

test: $(TEST)
	./$(TEST)

results: $(APP)
	./$(APP) all 100

demo: $(APP)
	./$(APP) convert data/sheet.txt out
	./$(APP) preview 7A3

clean:
	-$(RM_F) exam_guard$(EXE) tests$(if $(EXE),\,/)run_tests$(EXE)

.PHONY: all test results demo clean
