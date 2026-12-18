CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

glasses_exam: src/main.cpp src/image.h src/glyph.h src/display.h src/camera.h src/question.h src/exam.h src/experiment.h src/sheet.h src/source.h src/alternate.h src/docfile.h src/importer.h src/region.h src/server.h
	$(CXX) $(CXXFLAGS) -o $@ src/main.cpp

run: glasses_exam
	./glasses_exam

clean:
	rm -f glasses_exam results/*.bmp results/*.csv
