// experiment.h - 촬영 공격 시뮬레이션과 노출별 실험
#pragma once
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include "alternate.h"
#include "camera.h"
#include "question.h"

struct ReadStats {
    int real = 0, fake = 0, other = 0, total = 0;
    double pct(int n) const { return total ? 100.0 * n / total : 0.0; }
};

inline const char* modeName(Protection m) {
    switch (m) {
        case Protection::Off: return "보호 끔";
        case Protection::MotionOnly: return "움직임만";
        case Protection::DecoyDominant: return "미끼 우세";
        default: return "움직임+미끼";
    }
}
inline const char* modeFile(Protection m) {
    switch (m) {
        case Protection::Off: return "off";
        case Protection::MotionOnly: return "motion";
        case Protection::DecoyDominant: return "decoy";
        default: return "protected";
    }
}

// 읽기 후보: 실제 값, 미끼 값, 그리고 비슷한 모양의 엉뚱한 값 2개
inline std::vector<std::string> makeCandidates(const ProtectedKey& k) {
    auto shift = [](const std::string& s, int d) {
        std::string r = s;
        for (auto& c : r) {
            if (c >= '0' && c <= '9') c = static_cast<char>('0' + (c - '0' + d) % 10);
            else c = static_cast<char>('A' + (std::toupper(c) - 'A' + d) % 6);
        }
        return r;
    };
    std::vector<std::string> cand = {k.real, k.fake};
    std::set<std::string> seen(cand.begin(), cand.end());
    for (int d : {3, 7, 5, 9}) {
        std::string s = shift(k.real, d);
        if (seen.insert(s).second) cand.push_back(s);
        if (cand.size() >= 4) break;
    }
    return cand;
}

inline ReadStats attackTrials(const ProtectedKey& key, Protection mode, double hz, double exposure, int trials,
                              unsigned seed, Image* sample = nullptr) {
    ReadStats st;
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> ph(0.0, 1.0);
    const auto cands = makeCandidates(key);
    Reader reader;
    CameraConfig cc;
    cc.exposure = exposure;
    CameraModel cam(cc);
    for (int i = 0; i < trials; ++i) {
        DisplayConfig dc;
        dc.hz = hz;
        dc.mode = mode;
        MotionDisplay disp(key.real, key.fake, dc, seed * 1000u + i);
        Image photo = cam.capture(disp, ph(rng), rng);
        if (i == 0 && sample) *sample = photo;
        ReadResult r = reader.read(photo, cands);
        ++st.total;
        if (r.value == key.real) ++st.real;
        else if (r.value == key.fake) ++st.fake;
        else ++st.other;
    }
    return st;
}

// 문항별 AI 안경 촬영 공격 시뮬레이션
inline void runAttack(const std::vector<std::unique_ptr<Question>>& qs, const std::string& outDir, double hz,
                      double exposure, int trials) {
    std::cout << "\n=== AI 안경 촬영 공격 시뮬레이션 (주사율 " << hz << "Hz, 노출 1/" << std::lround(1.0 / exposure)
              << "초, 문항당 " << trials << "회 촬영) ===\n";
    std::cout << "AI가 사진 한 장을 보고 후보 4개 중 하나를 고른다고 가정해요.\n\n";
    int idx = 0, protectedQs = 0;
    int realOff = 0, realOn = 0, fakeOn = 0, totalOn = 0, realMo = 0;
    for (const auto& q : qs) {
        ++idx;
        if (!q->key().valid()) {
            std::cout << "문항 " << idx << ": 보호 값 없음 (일반 글자라서 AI가 그대로 읽어요)\n";
            continue;
        }
        ++protectedQs;
        std::cout << "문항 " << idx << ": 실제 값 [" << q->key().real << "], 미끼 값 [" << q->key().fake << "]\n";
        for (Protection m : {Protection::Off, Protection::MotionOnly, Protection::MotionDecoy}) {
            Image sample;
            ReadStats s = attackTrials(q->key(), m, hz, exposure, trials, 100 + idx, &sample);
            sample.scaled(3).saveBMP(outDir + "/Q" + std::to_string(idx) + "_" + modeFile(m) + ".bmp");
            std::cout << "  " << std::left << std::setw(12) << modeName(m) << std::right
                      << " 실제 값 읽음 " << std::setw(5) << std::fixed << std::setprecision(1) << s.pct(s.real)
                      << "%   미끼 값 읽음 " << std::setw(5) << s.pct(s.fake) << "%   기타 " << std::setw(5)
                      << s.pct(s.other) << "%\n";
            if (m == Protection::Off) realOff += s.real;
            if (m == Protection::MotionOnly) realMo += s.real;
            if (m == Protection::MotionDecoy) {
                realOn += s.real;
                fakeOn += s.fake;
                totalOn += s.total;
            }
        }
    }
    if (protectedQs) {
        const int totalOff = protectedQs * trials;
        std::cout << "\n[요약] 보호 값이 있는 " << protectedQs << "문항 평균\n"
                  << "  보호 끔     : AI가 실제 값을 읽은 비율 " << std::fixed << std::setprecision(1)
                  << 100.0 * realOff / totalOff << "%\n"
                  << "  움직임만(권장): AI가 실제 값을 읽은 비율 " << 100.0 * realMo / totalOff << "% (후보 4개, 우연 25%)\n"
                  << "  움직임+미끼 : AI가 실제 값을 읽은 비율 " << 100.0 * realOn / totalOn
                  << "%, 미끼 값을 읽은 비율 " << 100.0 * fakeOn / totalOn << "%\n"
                  << "촬영 사진 예시는 " << outDir << "/Q*_*.bmp 에 저장했어요.\n";
    }
}

// 노출 시간과 주사율에 따른 판독률 표 (CSV도 저장)
inline void runExperiment(const std::string& csvPath, int trials) {
    const ProtectedKey key{"380", "120"};
    const std::vector<double> exps = {1.0 / 500, 1.0 / 250, 1.0 / 120, 1.0 / 60, 1.0 / 30};
    const std::vector<double> hzs = {120, 60};
    const Protection modes[] = {Protection::Off, Protection::MotionOnly, Protection::MotionDecoy};
    std::ofstream csv(csvPath);
    csv << "hz,exposure_s,mode,real_pct,fake_pct,other_pct\n";
    std::cout << "\n=== 노출 시간별 판독률 (값 " << key.real << ", 미끼 " << key.fake << ", 조건당 " << trials
              << "회) ===\n표 안의 숫자: 실제 값을 읽은 % / 미끼 값을 읽은 %\n";
    for (double hz : hzs) {
        std::cout << "\n[주사율 " << hz << "Hz]\n"
                  << std::left << std::setw(10) << "노출" << std::setw(16) << "보호 끔" << std::setw(16) << "움직임만"
                  << std::setw(16) << "움직임+미끼" << "\n";
        for (double e : exps) {
            std::cout << std::left << std::setw(10) << ("1/" + std::to_string(std::lround(1.0 / e)));
            for (Protection m : modes) {
                ReadStats s = attackTrials(key, m, hz, e, trials, 7);
                char buf[40];
                std::snprintf(buf, sizeof buf, "%.0f%% / %.0f%%", s.pct(s.real), s.pct(s.fake));
                std::cout << std::left << std::setw(16) << buf;
                csv << hz << "," << e << "," << modeFile(m) << "," << s.pct(s.real) << "," << s.pct(s.fake) << ","
                    << s.pct(s.other) << "\n";
            }
            std::cout << "\n";
        }
    }
    std::cout << "\nCSV 저장: " << csvPath << "\n";
}

// 미끼 우세 방식: 사람이 읽기 쉬운 실제 글자 + 카메라에 더 강하게 찍히는 미끼. 값 쌍을 무작위로 바꿔 가며 측정
inline void runDecoyStudy(const std::string& csvPath, int trials) {
    const std::vector<double> exps = {1.0 / 500, 1.0 / 250, 1.0 / 120, 1.0 / 60, 1.0 / 30};
    std::ofstream csv(csvPath);
    csv << "hz,exposure_s,mode,real_pct,fake_pct,other_pct\n";
    std::cout << "\n=== 미끼 우세 방식: AI가 고른 값 (무작위 값 쌍 " << trials << "회) ===\n"
              << "표: 실제 값을 읽음(=정답) % / 미끼 값을 읽음(=오답) %   (우연이면 25% / 25%)\n";
    for (double hz : {120.0, 240.0}) {
        std::cout << "\n[주사율 " << hz << "Hz]\n" << std::left << std::setw(10) << "노출" << std::setw(18) << "보호 끔"
                  << std::setw(18) << "미끼 우세" << "\n";
        for (double e : exps) {
            std::cout << std::left << std::setw(10) << ("1/" + std::to_string(std::lround(1.0 / e)));
            for (Protection m : {Protection::Off, Protection::DecoyDominant}) {
                std::mt19937 rng(99);
                ReadStats st;
                CameraConfig cc;
                cc.exposure = e;
                CameraModel cam(cc);
                Reader reader;
                for (int i = 0; i < trials; ++i) {
                    auto rv = [&]() { std::string t; for (int j = 0; j < 3; ++j) t += char('0' + rng() % 10); return t; };
                    ProtectedKey key{rv(), rv()};
                    if (key.fake == key.real) key.fake = "000", key.real = key.real == "000" ? "111" : key.real;
                    DisplayConfig dc;
                    dc.hz = hz;
                    dc.mode = m;
                    MotionDisplay disp(key.real, key.fake, dc, 900 + i);
                    Image ph = cam.capture(disp, std::uniform_real_distribution<double>(0, 1)(rng), rng);
                    ReadResult r = reader.read(ph, makeCandidates(key), true);
                    ++st.total;
                    if (r.value == key.real) ++st.real; else if (r.value == key.fake) ++st.fake; else ++st.other;
                }
                char buf[40];
                std::snprintf(buf, sizeof buf, "%.0f%% / %.0f%%", st.pct(st.real), st.pct(st.fake));
                std::cout << std::left << std::setw(18) << buf;
                csv << hz << "," << e << "," << modeFile(m) << "," << st.pct(st.real) << "," << st.pct(st.fake) << "," << st.pct(st.other) << "\n";
            }
            std::cout << "\n";
        }
    }
}

// ---------- 프레임 교대(메인 방식 1) 검증 ----------
// 사람 눈(두 장의 평균)이 진짜 글자를 잘 복원하는지, 카메라가 한 장 찍으면 무엇을 읽는지 잰다.
// 판독기는 후보 값을 알고 비교하는 템플릿 매칭이라서, 실제 AI보다 강한(최악의) 공격자예요.
inline void runAlternationStudy(const std::vector<std::unique_ptr<Question>>& qs, const std::string& csvPath,
                                double hz, int trials) {
    std::ofstream csv(csvPath);
    csv << "hz,exposure_s,tile,real_pct,fake_pct,other_pct,human_error\n";
    std::cout << "\n=== 프레임 교대 시뮬레이션 (주사율 " << hz << "Hz, 시행 " << trials << "회) ===\n"
              << "사람 오차: 두 장의 평균이 진짜 글자와 어긋난 정도 (0이면 완벽)\n\n"
              << "노출      타일   진짜 읽음  가짜 읽음  기타    사람 오차\n";
    const double exposures[] = {1.0 / 1000, 1.0 / 250, 1.0 / 60};
    for (double e : exposures) {
        for (int tile : {0, 28}) {
            ReadStats st;
            float err = 0;
            for (const auto& q : qs) {
                if (!q->key().valid()) continue;
                const ProtectedKey& key = q->key();
                const auto cands = makeCandidates(key);
                Reader reader(AlternatingDisplay::kDefaultScale);
                CameraConfig cc;
                cc.exposure = e;
                CameraModel cam(cc);
                std::mt19937 rng(7);
                std::uniform_real_distribution<double> ph(0.0, 2.0 / hz);
                for (int i = 0; i < trials; ++i) {
                    AlternationConfig ac;
                    ac.hz = hz;
                    ac.tile = tile;
                    AlternatingDisplay disp(key.real, key.fake, ac, 100u + i);
                    err = std::max(err, disp.selfCheckError());
                    Image photo = cam.capture(disp, ph(rng), rng);
                    ReadResult r = reader.read(photo, cands, true);  // 글자가 어두워도 밝아도 읽는 공격자
                    ++st.total;
                    if (r.value == key.real) ++st.real;
                    else if (r.value == key.fake) ++st.fake;
                    else ++st.other;
                }
            }
            std::printf("1/%-6d %-5s %8.1f%% %9.1f%% %6.1f%% %10.2f\n", static_cast<int>(std::round(1 / e)),
                        tile ? "켬" : "끔", st.pct(st.real), st.pct(st.fake), st.pct(st.other), err);
            csv << hz << "," << e << "," << tile << "," << st.pct(st.real) << "," << st.pct(st.fake) << ","
                << st.pct(st.other) << "," << err << "\n";
        }
    }
    std::cout << "\n해석: 사람 오차가 0에 가까우면 사람 눈에는 진짜 글자만 보인다는 뜻이에요.\n"
              << "진짜 읽음이 높으면, 후보를 알고 비교하는 정밀 공격에는 한 장으로도 뚫린다는 뜻이에요.\n";
}
