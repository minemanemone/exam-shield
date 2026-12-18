// glasses_exam의 실제 MotionDisplay로 움직임 글자 프레임을 뽑는다 (영상용).
// 영상은 30fps, 화면은 120Hz라 영상 프레임 i는 화면 프레임 k = i * 120 / 30.
// 점이 H.264에서 뭉개지지 않게 4배 확대해서 저장한다.
#include <cstdio>
#include <string>
#include "display.h"

int main(int argc, char** argv) {
    const std::string outDir = argc > 1 ? argv[1] : "assets/motion";
    DisplayConfig cfg;                  // 팀 설계 기본값 (120Hz, 속도 40, 점 2px)
    cfg.mode = Protection::MotionOnly;  // --attack 요약의 "움직임만(권장)" 설정
    MotionDisplay d("380", "120", cfg, 7);
    const int fps = 30, frames = 90;
    for (int i = 0; i < frames; ++i) {
        const long k = static_cast<long>(i * cfg.hz / fps);
        char name[64];
        std::snprintf(name, sizeof name, "/f_%03d.bmp", i);
        if (!d.frame(k).scaled(4).saveBMP(outDir + name)) return 1;
    }
    std::printf("saved %d frames to %s\n", frames, outDir.c_str());
    return 0;
}
