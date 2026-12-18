CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

# --serve(웹 화면 서버)는 소켓을 쓴다. Windows에서는 winsock 링크가 필요하다.
ifeq ($(OS),Windows_NT)
LDLIBS ?= -lws2_32
endif

.PHONY: run test clean

glasses_exam: src/main.cpp src/image.h src/glyph.h src/display.h src/camera.h src/question.h src/exam.h src/experiment.h src/sheet.h src/source.h src/alternate.h src/docfile.h src/importer.h src/region.h src/server.h
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp $(LDLIBS)

run: glasses_exam
	./glasses_exam

run_tests: tests/test_display.cpp src/display.h src/glyph.h src/image.h src/source.h
	$(CXX) $(CXXFLAGS) -I src -o $@ tests/test_display.cpp

test: run_tests
	./run_tests

clean:
	rm -f glasses_exam run_tests results/*.bmp results/*.csv
