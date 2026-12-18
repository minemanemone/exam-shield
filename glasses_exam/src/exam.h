// exam.h - 시험 진행, 채점, 결과 저장, 터미널 보호 화면 재생
#pragma once
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <thread>
#include <random>
#include "alternate.h"
#include "camera.h"
#include "display.h"
#include "question.h"

// 터미널에 움직임 글자를 재생해요. (터미널은 120Hz 깜빡임을 못 보여서 미끼는 끄고 재생)
inline void playInTerminal(const ProtectedKey& key, double seconds = 5.0, int fps = 20,
                           Background background = Background::Static) {
    DisplayConfig dc;
    dc.mode = Protection::MotionOnly;
    dc.background = background;
    dc.speed = 40;
    dc.texAmp = 0.30;
    dc.block = 3;
    MotionDisplay disp(key.real, key.fake, dc, 42, 9);  // 글자 한 칸 9px, 점 3px → 획 두께 점 3개
    const int b = dc.block;
    const int cw = disp.width() / b, ch = disp.height() / b;
    std::cout << "\x1b[2J\x1b[?25l";
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < static_cast<int>(seconds * fps); ++i) {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        Image im = disp.frame(static_cast<long>(t * dc.hz));
        std::string out = "\x1b[H";
        for (int cy = 0; cy + 1 < ch; cy += 2) {  // 반블록 문자로 세로 두 칸을 한 줄에 표시 (칸이 정사각형이 돼요)
            for (int cx = 0; cx < cw; ++cx) {
                const float v1 = im.at(cx * b + b / 2, cy * b + b / 2), v2 = im.at(cx * b + b / 2, (cy + 1) * b + b / 2);
                out += "\x1b[38;5;" + std::to_string(232 + static_cast<int>(v1 / 256.f * 24)) + ";48;5;" +
                       std::to_string(232 + static_cast<int>(v2 / 256.f * 24)) + "m\xE2\x96\x80";
            }
            out += "\x1b[0m\n";
        }
        std::cout << out << "움직이는 점으로 보이는 값을 읽어 보세요. (" << std::fixed << std::setprecision(1)
                  << std::max(0.0, seconds - t) << "초 남음)   " << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(1000 / fps));
    }
    std::cout << "\x1b[?25h\x1b[0m\x1b[2J\x1b[H";
}

// 이미지를 터미널에 그려요 (반블록 문자로 세로 두 칸을 한 줄에 표시)
inline void drawImageInTerminal(const Image& im, int block = 3) {
    const int cw = im.width() / block, ch = im.height() / block;
    std::string out = "\x1b[H";
    for (int cy = 0; cy + 1 < ch; cy += 2) {
        for (int cx = 0; cx < cw; ++cx) {
            const float v1 = im.at(cx * block + block / 2, cy * block + block / 2);
            const float v2 = im.at(cx * block + block / 2, (cy + 1) * block + block / 2);
            out += "\x1b[38;5;" + std::to_string(232 + static_cast<int>(v1 / 256.f * 24)) + ";48;5;" +
                   std::to_string(232 + static_cast<int>(v2 / 256.f * 24)) + "m\xE2\x96\x80";
        }
        out += "\x1b[0m\n";
    }
    std::cout << out;
}

// 프레임 교대 화면 보기 (메인 방식 1): 1) A/B 번갈아 표시(실제는 120Hz, 여기서는 느리게) 2) 사람 눈에 보이는 화면(평균)
// 3) AI 안경이 찍은 사진 한 장 (카메라 모델)
inline void playAlternating(const std::string& real, const std::string& fake) {
    AlternationConfig ac;
    ac.tile = 28;
    AlternatingDisplay disp(real, fake, ac, 7, AlternatingDisplay::kDefaultScale);
    const Image a = disp.frameA(), b = disp.frameB(), human = disp.humanView();
    std::mt19937 rng(5);
    const Image photo = CameraModel().capture(disp, 0.002, rng);
    std::cout << "\x1b[2J\x1b[?25l";
    auto show = [&](const Image& im, const std::string& msg, double sec, int fps) {
        for (int i = 0; i < static_cast<int>(sec * fps); ++i) {
            drawImageInTerminal(im, 3);
            std::cout << msg << "   " << std::flush;
            std::this_thread::sleep_for(std::chrono::milliseconds(1000 / fps));
        }
    };
    // 1) A, B를 번갈아 표시 (초당 4번)
    for (int i = 0; i < 16; ++i) {
        drawImageInTerminal(i % 2 == 0 ? a : b, 3);
        std::cout << (i % 2 == 0 ? "A 화면" : "B 화면") << " - 두 화면을 번갈아 표시해요 (실제는 120Hz, 여기서는 느리게)   " << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    show(human, "사람 눈에 보이는 화면 - A와 B의 평균(진짜 글자)", 3.0, 10);
    show(photo, "AI 안경이 찍은 사진 한 장 - 가짜 글자가 섞여 찍혀요", 3.0, 10);
    std::cout << "\x1b[?25h\x1b[0m\x1b[2J\x1b[H";
}

struct ExamResult {
    std::string name;
    int correct = 0, total = 0;
};

class Exam {
public:
    explicit Exam(std::vector<std::unique_ptr<Question>> qs) : qs_(std::move(qs)) {}
    const std::vector<std::unique_ptr<Question>>& questions() const { return qs_; }

    ExamResult run(const std::string& name, std::istream& in, bool animate) const {
        ExamResult r;
        r.name = name;
        r.total = static_cast<int>(qs_.size());
        for (size_t i = 0; i < qs_.size(); ++i) {
            const Question& q = *qs_[i];
            std::cout << "\n------------------------------\n";
            q.print();
            if (q.key().valid()) {
                std::cout << "\n[보호 창] Enter를 누르면 5초 동안 값이 움직이는 점으로 표시돼요. (N = 화면의 값)\n";
                std::string dummy;
                std::getline(in, dummy);
                if (animate) playInTerminal(q.key());
                std::cout << "문제로 돌아왔어요.\n";
                q.print();
            }
            std::cout << "답: ";
            std::string ans;
            std::getline(in, ans);
            const bool ok = q.check(ans);
            if (ok) ++r.correct;
            std::cout << (ok ? "정답!" : "오답. 정답: " + q.answerText()) << "\n";
        }
        return r;
    }

    static void save(const ExamResult& r, const std::string& path) {
        std::ofstream f(path, std::ios::app);
        std::time_t t = std::time(nullptr);
        char buf[32];
        std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", std::localtime(&t));
        f << buf << "," << r.name << "," << r.correct << "/" << r.total << "\n";
    }

private:
    std::vector<std::unique_ptr<Question>> qs_;
};
