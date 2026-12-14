#pragma once
// exam.h — 터미널 시험 실행과 결과 저장
#include "display.h"
#include "question.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// 윈도우 콘솔에서 UTF-8 한글과 ANSI 색을 쓰게 한다.
inline void setupConsole() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode)) SetConsoleMode(h, mode | 0x0004 /*VT 처리*/);
#endif
}

inline std::string timestamp(const char* fmt = "%Y%m%d_%H%M%S") {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[64];
    std::strftime(buf, sizeof(buf), fmt, &tm);
    return buf;
}

struct AnswerRecord {
    int questionId = 0;
    std::string kind, given, correct;
    bool ok = false;
    double points = 0;
};

class Exam {
public:
    Exam(std::vector<std::unique_ptr<Question>> qs, DisplayConfig terminalCfg = terminalConfig())
        : questions_(std::move(qs)), cfg_(terminalCfg) {}

    // 터미널용 설정: 터미널 한 칸(반 칸 2개)이 점 하나. 획 굵기 = 4칸.
    static DisplayConfig terminalConfig() {
        DisplayConfig c;
        c.hz = 20;
        c.speed = 8;   // 칸/초
        c.block = 1;   // 터미널 한 칸 (화면 px 1개가 아님)
        c.scale = 4;
        c.margin = 3;
        return c;
    }

    // 움직이는 값 창을 터미널에 seconds 초 동안 재생 (반 칸 문자 ▀ 사용)
    static void playInTerminal(const std::string& value, const DisplayConfig& cfg, double seconds, std::ostream& out,
                               uint32_t seed) {
        DisplayConfig c = cfg;
        c.seed = seed;
        MotionDisplay d(c, value);
        const int W = d.width(), H = d.height();
        const int lines = (H + 1) / 2;
        const long frames = static_cast<long>(seconds * c.hz);
        auto start = std::chrono::steady_clock::now();
        for (long k = 0; k < frames; ++k) {
            const Image f = d.frame(k);
            std::string s;
            s.reserve(static_cast<size_t>(W) * lines * 24);
            int lastFg = -1, lastBg = -1;
            for (int ly = 0; ly < lines; ++ly) {
                for (int x = 0; x < W; ++x) {
                    const int top = Image::toByte(f.at(x, 2 * ly), 0, 1);
                    const int bot = 2 * ly + 1 < H ? Image::toByte(f.at(x, 2 * ly + 1), 0, 1) : 0;
                    if (top != lastFg) {
                        s += "\x1b[38;2;" + std::to_string(top) + ";" + std::to_string(top) + ";" + std::to_string(top) + "m";
                        lastFg = top;
                    }
                    if (bot != lastBg) {
                        s += "\x1b[48;2;" + std::to_string(bot) + ";" + std::to_string(bot) + ";" + std::to_string(bot) + "m";
                        lastBg = bot;
                    }
                    s += "\xE2\x96\x80";  // ▀
                }
                s += "\x1b[0m\n";
                lastFg = lastBg = -1;
            }
            if (k + 1 < frames) s += "\x1b[" + std::to_string(lines) + "A";
            out << s << std::flush;
            std::this_thread::sleep_until(start + std::chrono::microseconds(static_cast<long long>((k + 1) * 1e6 / c.hz)));
        }
        out << "\x1b[0m" << std::flush;
    }

    void run(std::istream& in, std::ostream& out, double playSeconds = 5.0) {
        records_.clear();
        std::mt19937 rng(std::random_device{}());
        out << "\n=== 시험 시작 (" << questions_.size() << "문제) ===\n"
            << "㉠ 같은 표시의 값은 움직이는 점 창에서 읽으세요. 안쪽 점만 아래로 흐릅니다.\n";
        for (const auto& q : questions_) {
            out << "\n--- 문제 " << q->id << " (" << q->kind() << ", " << q->points << "점) ---\n";
            q->show(out);
            std::string ans;
            while (true) {
                for (const ProtectedKey& k : q->keys) {
                    out << "\n" << k.marker << " 값 창 (" << playSeconds << "초)\n";
                    playInTerminal(k.real, cfg_, playSeconds, out, rng());
                }
                out << "답 입력 (r = 값 창 다시 보기): " << std::flush;
                if (!std::getline(in, ans)) ans.clear();
                if (glyph::normalize(ans) != "R") break;
            }
            AnswerRecord r;
            r.questionId = q->id;
            r.kind = q->kind();
            r.given = ans;
            r.correct = q->correctAnswer();
            r.ok = q->check(ans);
            r.points = r.ok ? q->points : 0.0;
            records_.push_back(r);
        }
        out << "\n점수: " << score() << " / " << maxScore() << "\n";
    }

    double score() const {
        double s = 0;
        for (const AnswerRecord& r : records_) s += r.points;
        return s;
    }
    double maxScore() const {
        double s = 0;
        for (const auto& q : questions_) s += q->points;
        return s;
    }
    const std::vector<AnswerRecord>& records() const { return records_; }

    bool saveResult(const std::string& path) const {
        std::error_code ec;
        const std::filesystem::path p(path);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
        std::ofstream o(path, std::ios::binary);
        if (!o) return false;
        o << "시험 결과 " << timestamp("%Y-%m-%d %H:%M:%S") << "\n";
        o << "점수 " << score() << " / " << maxScore() << "\n\n";
        o << "문제,유형,입력,정답,정오,득점\n";
        for (const AnswerRecord& r : records_)
            o << r.questionId << "," << r.kind << "," << r.given << "," << r.correct << "," << (r.ok ? "O" : "X") << ","
              << r.points << "\n";
        return static_cast<bool>(o);
    }

private:
    std::vector<std::unique_ptr<Question>> questions_;
    DisplayConfig cfg_;
    std::vector<AnswerRecord> records_;
};
