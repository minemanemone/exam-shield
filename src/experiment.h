#pragma once
// experiment.h — 공격 시뮬레이션, 노출 x 주사율 표, 설계 비교, CSV/Markdown 출력
//
// 매 시행마다: 무작위 3글자 값(0-9A-F) + 다른 후보 3개 → 화면 생성 → 카메라로 촬영 → 공격자가 4개 중 고름.
// 우연히 맞힐 확률은 25%. 판정은 z = (성공률-0.25)/표준오차 로 한다:
//   z >= 3  : 누출 (우연으로 설명 안 됨),  성공률 >= 90% 이면 "읽힘"
//   z <= -3 : 우연 이하 (미끼에 속음)
//   그 외   : 우연 수준
#include "camera.h"
#include "display.h"
#include "question.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <random>
#include <sstream>
#include <string>
#include <vector>

struct AttackResult {
    std::string attack, condition, method;
    int success = 0, trials = 0;

    double rate() const { return trials ? static_cast<double>(success) / trials : 0.0; }
    double z() const { return trials ? (rate() - 0.25) / std::sqrt(0.25 * 0.75 / trials) : 0.0; }
    double ci95() const { return trials ? 1.96 * std::sqrt(std::max(rate() * (1 - rate()), 1e-9) / trials) : 0.0; }
    std::string verdict() const {
        if (!trials) return "-";
        if (z() >= 3.0) return rate() >= 0.9 ? "읽힘" : "누출";
        if (z() <= -3.0) return "우연 이하";
        return "우연 수준";
    }
};

struct FeatureSpec {
    std::string name;
    std::function<Image(const std::vector<Image>&)> fn;
    bool edge = false;  // 경계 템플릿 사용
    bool vote = false;  // 사진마다 따로 판독 후 다수결
};

namespace specs {
inline FeatureSpec single(Feature f) {
    return {featureName(f), [f](const std::vector<Image>& v) { return features::compute(f, v.front()); },
            f == Feature::EdgeSeam, false};
}
inline FeatureSpec vote(Feature f) {
    FeatureSpec s = single(f);
    s.name = std::string("장별판독+다수결:") + featureName(f);
    s.vote = true;
    return s;
}
inline FeatureSpec averaged(Feature f) {
    return {std::string("픽셀평균→") + featureName(f),
            [f](const std::vector<Image>& v) { return features::compute(f, features::average(v)); },
            f == Feature::EdgeSeam, false};
}
inline FeatureSpec temporal() {
    return {featureName(Feature::TemporalDiff), [](const std::vector<Image>& v) { return features::temporalDiff(v); },
            false, false};
}
// 공격자는 속도와 촬영 간격을 안다고 가정: 이동 거리 shift(px) 만큼 민 상관
inline FeatureSpec motion(int shift) {
    return {std::string(featureName(Feature::MotionCorr)) + "(" + std::to_string(shift) + "px)",
            [shift](const std::vector<Image>& v) { return features::motionCorr(v, shift); }, false, false};
}
// 블록 단위 이동이라 실제 이동 거리는 블록 배수
inline int expectedShift(const DisplayConfig& d, double interval) {
    const int b = std::max(1, d.block);
    return std::max(b, static_cast<int>(std::lround(d.speed * interval / b)) * b);
}
inline std::vector<FeatureSpec> allSingle() {
    return {single(Feature::Intensity), single(Feature::LocalVariance), single(Feature::EdgeSeam),
            single(Feature::GridPhase), single(Feature::MotionBlur)};
}
}  // namespace specs

namespace textfmt {
// 터미널 표시 폭 (한글 등 전각 = 2칸)
inline int displayWidth(const std::string& s) {
    int w = 0;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp;
        int len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; len = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; len = 3; }
        else { cp = c & 0x07; len = 4; }
        for (int k = 1; k < len && i + static_cast<size_t>(k) < s.size(); ++k)
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + static_cast<size_t>(k)]) & 0x3F);
        i += static_cast<size_t>(len);
        const bool wide = (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) ||
                          (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) ||
                          (cp >= 0xFF00 && cp <= 0xFF60) || (cp >= 0x3200 && cp <= 0x32FF);
        w += wide ? 2 : 1;
    }
    return w;
}
inline std::string pad(const std::string& s, int width) {
    const int w = displayWidth(s);
    return w >= width ? s : s + std::string(static_cast<size_t>(width - w), ' ');
}
inline std::string pct(double r) {
    std::ostringstream o;
    o << std::fixed << std::setprecision(1) << r * 100 << "%";
    return o.str();
}
inline std::string expo(double e) {
    std::ostringstream o;
    o << "1/" << static_cast<int>(std::lround(1.0 / e));
    return o.str();
}
}  // namespace textfmt

class Experiment {
public:
    Experiment(DisplayConfig base = {}, int trials = 100, uint32_t seed = 20261214, bool verbose = true)
        : base_(base), trials_(std::max(1, trials)), seed_(seed), verbose_(verbose) {}

    int trials() const { return trials_; }

    static CameraConfig camera(double exposure) {
        CameraConfig c;
        c.exposure = exposure;
        return c;
    }

    // 한 가지 조건(화면 설정, 카메라, 촬영 횟수/간격)에서 여러 공격 방법을 같은 사진으로 평가
    std::vector<AttackResult> run(const std::string& attack, const std::string& condition, DisplayConfig dc,
                                  const CameraConfig& cc, int shots, double interval,
                                  const std::vector<FeatureSpec>& feats, int trials = 0) const {
        if (trials <= 0) trials = trials_;
        std::vector<AttackResult> res;
        for (const FeatureSpec& f : feats) res.push_back({attack, condition, f.name, 0, 0});
        std::mt19937 rng(seed_ ^ static_cast<uint32_t>(std::hash<std::string>{}(attack + "|" + condition)));
        CameraModel cam(cc);
        Reader reader(dc);
        std::uniform_real_distribution<double> start(0.0, 10.0);
        for (int t = 0; t < trials; ++t) {
            std::vector<std::string> cands;
            while (cands.size() < 4) {
                const std::string v = randomValue(dc.maxChars, false, rng);
                if (std::find(cands.begin(), cands.end(), v) == cands.end()) cands.push_back(v);
            }
            // cands[0] = 정답, cands[1] = 미끼. 섞어서 위치는 모르게 한다.
            const std::string real = cands[0], fake = cands[1];
            std::shuffle(cands.begin(), cands.end(), rng);
            const int realIdx = static_cast<int>(std::find(cands.begin(), cands.end(), real) - cands.begin());

            dc.seed = rng();
            MotionDisplay disp(dc, real, fake);
            const double t0 = start(rng);
            std::vector<Image> photos;
            for (int i = 0; i < shots; ++i) photos.push_back(cam.capture(disp, t0 + i * interval, rng));

            for (size_t fi = 0; fi < feats.size(); ++fi) {
                const FeatureSpec& f = feats[fi];
                int pick;
                if (f.vote) {
                    std::vector<int> votes(cands.size(), 0);
                    for (const Image& p : photos) ++votes[static_cast<size_t>(reader.choose(f.fn({p}), cands, f.edge, rng))];
                    const int best = *std::max_element(votes.begin(), votes.end());
                    std::vector<int> ties;
                    for (size_t i = 0; i < votes.size(); ++i)
                        if (votes[i] == best) ties.push_back(static_cast<int>(i));
                    pick = ties[std::uniform_int_distribution<size_t>(0, ties.size() - 1)(rng)];
                } else {
                    pick = reader.choose(f.fn(photos), cands, f.edge, rng);
                }
                res[fi].success += (pick == realIdx);
                res[fi].trials++;
            }
        }
        if (verbose_) {
            std::cout << "  " << textfmt::pad(attack, 30) << " " << textfmt::pad(condition, 22);
            for (const AttackResult& r : res) std::cout << " " << r.method << "=" << textfmt::pct(r.rate());
            std::cout << "\n" << std::flush;
        }
        return res;
    }

    // 여러 방법 중 공격자에게 가장 좋은 것 (방어 측에 가장 나쁜 경우)
    static AttackResult worst(const std::vector<AttackResult>& rs, const std::string& attack, const std::string& cond) {
        AttackResult w{attack, cond, "-", 0, 0};
        for (const AttackResult& r : rs)
            if (w.trials == 0 || r.rate() > w.rate()) {
                w = r;
                w.attack = attack;
                w.condition = cond;
                w.method = "최댓값(" + r.method + ")";
            }
        return w;
    }

    // 6장의 공격 1~7
    std::vector<AttackResult> attackSuite() const {
        std::vector<AttackResult> all;
        auto add = [&all](const std::vector<AttackResult>& v) { all.insert(all.end(), v.begin(), v.end()); };
        const int exps[] = {500, 250, 125, 60, 30};

        DisplayConfig none = base_;
        none.protection = Protection::None;
        add(run("1. 보호 없는 사진(기준선)", "E=1/125", none, camera(1.0 / 125), 1, 0, {specs::single(Feature::Intensity)}));

        for (int e : exps)
            add(run("2. 보호된 사진 한 장", "E=1/" + std::to_string(e), base_, camera(1.0 / e), 1, 0,
                    {specs::single(Feature::Intensity)}));

        for (int e : {500, 60})
            add(run("3. 경계 이음새", "E=1/" + std::to_string(e), base_, camera(1.0 / e), 1, 0,
                    {specs::single(Feature::EdgeSeam)}));

        for (int e : {500, 60})
            add(run("4. 격자 위상", "E=1/" + std::to_string(e), base_, camera(1.0 / e), 1, 0,
                    {specs::single(Feature::GridPhase)}));

        add(run("5. 라이브AI 1fps x5장", "E=1/60, 간격 1초", base_, camera(1.0 / 60), 5, 1.0,
                {specs::vote(Feature::Intensity), specs::vote(Feature::LocalVariance), specs::averaged(Feature::Intensity),
                 specs::averaged(Feature::LocalVariance), specs::temporal(), specs::motion(specs::expectedShift(base_, 1.0))}));

        for (double sp : {20.0, 40.0, 80.0, 160.0}) {
            DisplayConfig d = base_;
            d.speed = sp;
            for (int e : {125, 60, 30})
                add(run("6. 사진 한 장 번짐 분석", "속도 " + std::to_string(static_cast<int>(sp)) + ", E=1/" + std::to_string(e), d,
                        camera(1.0 / e), 1, 0, {specs::single(Feature::LocalVariance), specs::single(Feature::MotionBlur)}));
        }

        for (int fps : {30, 60})
            add(run("7. 영상 프레임 움직임 분석", std::to_string(fps) + "fps x8프레임", base_, camera(0.5 / fps), 8, 1.0 / fps,
                    {specs::temporal(), specs::motion(base_.block)}));
        return all;
    }

    // 노출 x 주사율 표: 각 칸 = 사진 한 장 공격 5가지 중 최댓값
    std::vector<AttackResult> exposureTable(std::ostream& out) const {
        const int exps[] = {500, 250, 125, 60, 30};
        const double hzs[] = {60, 120, 144, 240};
        std::vector<AttackResult> cells;
        for (int e : exps)
            for (double hz : hzs) {
                DisplayConfig d = base_;
                d.hz = hz;
                const std::string cond = "E=1/" + std::to_string(e) + ", " + std::to_string(static_cast<int>(hz)) + "Hz";
                cells.push_back(worst(run("노출x주사율", cond, d, camera(1.0 / e), 1, 0, specs::allSingle()), "노출x주사율", cond));
            }
        out << "\n[노출 x 주사율] 사진 한 장, 공격 5가지 중 최고 성공률 (우연 = 25%, 시행 " << trials_ << "회)\n";
        out << textfmt::pad("노출\\주사율", 12);
        for (double hz : hzs) out << textfmt::pad(std::to_string(static_cast<int>(hz)) + "Hz", 16);
        out << "\n";
        size_t i = 0;
        for (int e : exps) {
            out << textfmt::pad("1/" + std::to_string(e), 12);
            for (size_t h = 0; h < std::size(hzs); ++h, ++i)
                out << textfmt::pad(textfmt::pct(cells[i].rate()) + " " + cells[i].verdict(), 16);
            out << "\n";
        }
        return cells;
    }

    // 금지한 설정들이 왜 금지인지, 그리고 정지 배경의 한계를 보여주는 비교
    std::vector<AttackResult> designComparison(int trials = 0) const {
        if (trials <= 0) trials = std::max(20, trials_ / 2);
        struct Design { std::string name; DisplayConfig cfg; };
        std::vector<Design> designs;
        designs.push_back({"설계값", base_});
        { DisplayConfig d = base_; d.soft = true; d.blockStep = false; designs.push_back({"soft 질감(금지)", d}); }
        { DisplayConfig d = base_; d.blockStep = false; designs.push_back({"픽셀단위 이동(금지)", d}); }
        { DisplayConfig d = base_; d.block = 1; designs.push_back({"1px 점(금지)", d}); }
        { DisplayConfig d = base_; d.speed = 160; designs.push_back({"속도 160(금지)", d}); }
        { DisplayConfig d = base_; d.decoy = true; designs.push_back({"미끼 on", d}); }
        { DisplayConfig d = base_; d.background = Background::Opposite; designs.push_back({"배경 반대방향 이동", d}); }
        { DisplayConfig d = base_; d.background = Background::Twinkle; designs.push_back({"배경 반짝임", d}); }
        { DisplayConfig d = base_; d.background = Background::Twinkle; d.speed = 20; designs.push_back({"배경 반짝임+속도20", d}); }

        std::vector<AttackResult> rows;
        for (const Design& d : designs) {
            rows.push_back(worst(run("설계비교:" + d.name, "사진 E=1/500", d.cfg, camera(1.0 / 500), 1, 0, specs::allSingle(), trials),
                                 d.name, "사진 한 장 E=1/500"));
            rows.push_back(worst(run("설계비교:" + d.name, "사진 E=1/60", d.cfg, camera(1.0 / 60), 1, 0, specs::allSingle(), trials),
                                 d.name, "사진 한 장 E=1/60"));
            rows.push_back(worst(run("설계비교:" + d.name, "라이브AI 5장", d.cfg, camera(1.0 / 60), 5, 1.0,
                                     {specs::vote(Feature::LocalVariance), specs::averaged(Feature::Intensity),
                                      specs::averaged(Feature::LocalVariance), specs::temporal(),
                                      specs::motion(specs::expectedShift(d.cfg, 1.0))},
                                     trials),
                                 d.name, "라이브AI 1fps x5"));
            rows.push_back(worst(run("설계비교:" + d.name, "영상 30fps", d.cfg, camera(1.0 / 60), 8, 1.0 / 30,
                                     {specs::temporal(), specs::motion(d.cfg.block)}, trials),
                                 d.name, "영상 30fps"));
        }
        return rows;
    }

    static void printTable(const std::vector<AttackResult>& rs, std::ostream& out) {
        out << textfmt::pad("공격", 30) << textfmt::pad("조건", 24) << textfmt::pad("방법", 34) << textfmt::pad("성공률", 10)
            << textfmt::pad("95%CI", 10) << "판정\n";
        out << std::string(116, '-') << "\n";
        for (const AttackResult& r : rs) {
            out << textfmt::pad(r.attack, 30) << textfmt::pad(r.condition, 24) << textfmt::pad(r.method, 34)
                << textfmt::pad(textfmt::pct(r.rate()), 10) << textfmt::pad("±" + textfmt::pct(r.ci95()), 10) << r.verdict()
                << "\n";
        }
    }

    static bool writeCSV(const std::vector<AttackResult>& rs, const std::string& path) {
        std::error_code ec;
        const std::filesystem::path p(path);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
        std::ofstream o(path, std::ios::binary);
        if (!o) return false;
        o << "\xEF\xBB\xBF" << "attack,condition,method,success,trials,rate,ci95,verdict\n";
        for (const AttackResult& r : rs)
            o << '"' << r.attack << "\",\"" << r.condition << "\",\"" << r.method << "\"," << r.success << "," << r.trials << ","
              << std::fixed << std::setprecision(3) << r.rate() << "," << r.ci95() << "," << r.verdict() << "\n";
        return static_cast<bool>(o);
    }

    static std::string markdown(const std::vector<AttackResult>& rs) {
        std::ostringstream o;
        o << "| 공격 | 조건 | 방법 | 성공/시행 | 성공률 | 판정 |\n|---|---|---|---|---|---|\n";
        for (const AttackResult& r : rs)
            o << "| " << r.attack << " | " << r.condition << " | " << r.method << " | " << r.success << "/" << r.trials << " | "
              << textfmt::pct(r.rate()) << " ±" << textfmt::pct(r.ci95()) << " | " << r.verdict() << " |\n";
        return o.str();
    }

    static bool writeMarkdown(const std::vector<AttackResult>& rs, const std::string& path, const std::string& heading,
                              const std::string& note = "") {
        std::error_code ec;
        const std::filesystem::path p(path);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
        std::ofstream o(path, std::ios::binary);
        if (!o) return false;
        o << "# " << heading << "\n\n";
        if (!note.empty()) o << note << "\n\n";
        o << markdown(rs);
        return static_cast<bool>(o);
    }

private:
    DisplayConfig base_;
    int trials_;
    uint32_t seed_;
    bool verbose_;
};
