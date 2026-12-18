// alternate.h - 프레임 교대 화면 (메인 방식 1)
// 같은 자리에 두 장(A, B)을 주사율에 맞춰 번갈아 띄운다.
//   A = 가짜 글자,  B = 2 x 진짜 글자 - 가짜 글자   =>  (A + B) / 2 = 진짜 글자
// 사람 눈은 두 장의 평균을 보고, 카메라는 노출 시간 동안 들어온 장면만 담는다.
// 타일 섞기: 타일마다 A와 B의 역할을 무작위로 바꿔서, 한 장에 진짜 글이 통째로 모이지 않게 한다.
#pragma once
#include <cmath>
#include <random>
#include <stdexcept>
#include <string>
#include "glyph.h"
#include "image.h"
#include "source.h"

struct AlternationConfig {
    double hz = 120;       // 주사율
    float background = 160.f;  // 배경 밝기 (A, B가 0~255를 넘지 않게 가운데로 모아 둔다)
    float amplitude = 60.f;    // 글자 진하기
    int tile = 28;             // 타일 크기(px). 0이면 타일 섞기 끔
};

class AlternatingDisplay : public FrameSource {
public:
    static const int kDefaultScale = 12;
    static const int kMaxChars = 3;

    AlternatingDisplay(const std::string& real, const std::string& fake, const AlternationConfig& cfg,
                       unsigned seed = 1, int scale = kDefaultScale)
        : cfg_(cfg), real_(real), fake_(fake) {
        if (real == fake) throw std::invalid_argument("진짜 값과 가짜 값이 같아요");
        if (cfg.tile < 0) throw std::invalid_argument("타일 크기는 0 이상이어야 해요");
        if (cfg.hz <= 0) throw std::invalid_argument("주사율은 0보다 커야 해요");
        init(GlyphFont::makeMask(real, scale, kMaxChars), GlyphFont::makeMask(fake, scale, kMaxChars), seed);
    }
    // 문제지에서 잘라낸 영역의 모양(mask)으로 직접 만드는 생성자
    AlternatingDisplay(const Mask& real, const Mask& fake, const AlternationConfig& cfg, unsigned seed = 1)
        : cfg_(cfg) {
        init(real, fake, seed);
    }

private:
    void init(const Mask& mr, const Mask& mf, unsigned seed) {
        const AlternationConfig& cfg = cfg_;
        w_ = mr.w;
        h_ = mr.h;
        a_.assign(static_cast<size_t>(w_) * h_, 0.f);
        b_ = a_;
        std::mt19937 rng(seed);
        const int T = cfg.tile;
        const int tw = T ? (w_ + T - 1) / T : 1, th = T ? (h_ + T - 1) / T : 1;
        std::vector<char> flip(static_cast<size_t>(tw) * th, 0);
        if (T)
            for (auto& f : flip) f = (rng() & 1) ? 1 : 0;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const size_t i = static_cast<size_t>(y) * w_ + x;
                const float r = mr.at(x, y), f = mf.at(x, y);
                const float fake = clamp(cfg.background - cfg.amplitude * f);
                const float resid = clamp(cfg.background - cfg.amplitude * (2 * r - f));
                const bool swap = T && flip[static_cast<size_t>(y / T) * tw + x / T];
                a_[i] = swap ? resid : fake;
                b_[i] = swap ? fake : resid;
            }
    }

public:
    int width() const override { return w_; }
    int height() const override { return h_; }
    double refreshHz() const override { return cfg_.hz; }
    void rowAt(long k, int y, float* out) const override {
        const auto& src = (k % 2 == 0) ? a_ : b_;
        for (int x = 0; x < w_; ++x) out[x] = src[static_cast<size_t>(y) * w_ + x];
    }

    // 사람 눈이 보는 화면 = 두 장의 평균
    Image humanView() const {
        Image im(w_, h_);
        for (size_t i = 0; i < a_.size(); ++i) im[i] = (a_[i] + b_[i]) / 2;
        return im;
    }
    Image frameA() const { return toImage(a_); }
    Image frameB() const { return toImage(b_); }
    const AlternationConfig& config() const { return cfg_; }

    // 자체 점검: 두 장의 평균이 (배경 - 진하기 x 진짜 글자)와 같은지, 가장 크게 어긋난 정도를 돌려준다.
    float selfCheckError(int scale = kDefaultScale) const {
        const Mask mr = GlyphFont::makeMask(real_, scale, kMaxChars);
        float worst = 0;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                const size_t i = static_cast<size_t>(y) * w_ + x;
                const float expect = cfg_.background - cfg_.amplitude * mr.at(x, y);
                const float e = std::fabs((a_[i] + b_[i]) / 2 - expect);
                if (e > worst) worst = e;
            }
        return worst;
    }

private:
    static float clamp(float v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
    Image toImage(const std::vector<float>& v) const {
        Image im(w_, h_);
        for (size_t i = 0; i < v.size(); ++i) im[i] = v[i];
        return im;
    }

    AlternationConfig cfg_;
    std::string real_, fake_;
    int w_ = 0, h_ = 0;
    std::vector<float> a_, b_;
};
