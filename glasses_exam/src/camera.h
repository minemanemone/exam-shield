// camera.h - 카메라 촬영 모델과 판독기 (AI 안경이 사진 한 장을 찍어 읽는 과정을 흉내)
#pragma once
#include <cmath>
#include <random>
#include "display.h"
#include "glyph.h"

struct CameraConfig {
    double exposure = 1.0 / 250;  // 노출 시간(초)
    double readout = 0.025;       // 롤링 셔터: 맨 윗줄과 맨 아랫줄의 촬영 시간차(초)
    double noiseSigma = 5.0;      // 센서 잡음
    bool blur = true;
};

class CameraModel {
public:
    explicit CameraModel(const CameraConfig& c = CameraConfig()) : cfg_(c) {}
    const CameraConfig& config() const { return cfg_; }

    // 화면을 사진 한 장으로 찍기. phase는 촬영을 시작하는 시각(초)이에요.
    Image capture(const FrameSource& d, double phase, std::mt19937& rng) const {
        const int W = d.width(), H = d.height();
        const double hz = d.refreshHz();
        const int n = std::max(1, static_cast<int>(std::ceil(cfg_.exposure * hz * 2)));
        Image img(W, H);
        std::vector<float> row(W);
        for (int y = 0; y < H; ++y) {
            const double t0 = phase + cfg_.readout * y / H;  // 이 줄의 노출 시작 시각
            float* out = img.row(y);
            for (int i = 0; i < n; ++i) {
                const double t = t0 + (i + 0.5) / n * cfg_.exposure;
                d.rowAt(static_cast<long>(std::floor(t * hz)), y, row.data());
                for (int x = 0; x < W; ++x) out[x] += row[x] / n;
            }
        }
        if (cfg_.blur) img = img.blur3();
        std::normal_distribution<float> noise(0.f, static_cast<float>(cfg_.noiseSigma));
        for (size_t i = 0; i < img.size(); ++i) img[i] += noise(rng);
        img.clamp();
        return img;
    }

private:
    CameraConfig cfg_;
};

struct ReadResult {
    std::string value;
    double score;
};

// 판독기: 후보 값 중 사진에서 가장 어둡게 보이는(=글자 모양과 가장 닮은) 것을 고르는 템플릿 매칭
class Reader {
public:
    explicit Reader(int scale = MotionDisplay::kDefaultScale) : scale_(scale) {}
    // bothPolarities: 글자가 어두워도 밝아도 읽는 AI를 가정
    ReadResult read(const Image& img, const std::vector<std::string>& candidates, bool bothPolarities = false) const {
        const float m = img.mean();
        ReadResult best{"", -1e9};
        for (const auto& c : candidates) {
            Mask mk = GlyphFont::makeMask(c, scale_, MotionDisplay::kMaxChars);
            double mm = 0;
            for (uint8_t v : mk.d) mm += v;
            mm /= mk.d.size();
            double sxy = 0, sxx = 0, syy = 0;
            for (size_t i = 0; i < mk.d.size(); ++i) {
                const double x = img[i] - m, y = mk.d[i] - mm;
                sxy += x * y;
                sxx += x * x;
                syy += y * y;
            }
            double score = -sxy / (std::sqrt(sxx * syy) + 1e-9);  // 글자가 어두울수록 높은 점수
            if (bothPolarities) score = std::fabs(score);
            if (score > best.score) best = {c, score};
        }
        return best;
    }

private:
    int scale_;
};
