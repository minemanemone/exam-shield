// display.h - 움직임 글자 + 미끼 깜빡임 화면 (보호 화면)
#pragma once
#include <cmath>
#include <random>
#include "glyph.h"
#include "image.h"
#include "source.h"

enum class Protection { Off, MotionOnly, MotionDecoy, DecoyDominant };

struct DisplayConfig {
    double hz = 120;        // 화면 주사율
    double speed = 40;      // 점이 움직이는 속도 (px/초) - 느릴수록 눈이 편해요
    double texAmp = 0.30;   // 점 진하기 (0~1) - 낮을수록 눈이 편해요
    double decoyAmp = 0.40; // 미끼 진하기 (0~1)
    int block = 2;          // 점 한 칸 크기 (px) - 글자 획 두께의 1/5~1/6이 읽기 좋아요
    double realAmp = 0.25;  // (미끼 우세 모드) 사람이 읽는 실제 글자의 진하기
    double density = 1.0;
    int softPasses = 1;     // 번지게 하는 횟수: 클수록 구름처럼 몽글몽글한 큰 덩어리가 돼요
    bool soft = false;      // 점을 번지게 하면 글자 윤곽이 사진에 드러나요(경계 자국). 보안 때문에 끔   // 점이 있는 칸의 비율 (1.0이면 전부, 낮추면 듬성듬성)
    bool secure = false;    // true면 배경도 반대로 움직임 (보안 강함, 더 어지러움)
    Protection mode = Protection::MotionDecoy;
};

class MotionDisplay : public FrameSource {
public:
    static const int kDefaultScale = 12;  // 글자 한 칸 = 12px (획 두께가 점 6개 폭 → 읽기 쉬워요)
    static const int kMaxChars = 3;  // 보호 값은 최대 3글자

    MotionDisplay(const std::string& real, const std::string& fake, const DisplayConfig& cfg, unsigned seed = 1,
                  int scale = kDefaultScale)
        : cfg_(cfg), real_(real), fake_(fake),
          maskReal_(GlyphFont::makeMask(real, scale, kMaxChars)),
          maskFake_(GlyphFont::makeMask(fake, scale, kMaxChars)) {
        init(seed, 0);
    }
    // 문제지에서 잘라낸 영역(글자, 그림)의 모양(mask)으로 직접 만드는 생성자
    // texRows > 0 이면 점무늬가 그 줄 수마다 반복돼서, 일정한 프레임 수로 반복 재생할 수 있어요.
    MotionDisplay(const Mask& real, const Mask& fake, const DisplayConfig& cfg, unsigned seed, int texRows)
        : cfg_(cfg), maskReal_(real), maskFake_(fake) {
        init(seed, texRows);
    }

private:
    void init(unsigned seed, int texRows) {
        w_ = maskReal_.w;
        h_ = maskReal_.h;
        gw_ = w_ / cfg_.block + 2;
        gh_ = texRows > 0 ? texRows : h_ / cfg_.block + 2;
        std::mt19937 rng(seed);
        auto fill = [&](std::vector<float>& t) {
            t.resize(static_cast<size_t>(gw_) * gh_);
            for (auto& v : t) v = (std::generate_canonical<double, 16>(rng) < cfg_.density) ? ((rng() & 1) ? 1.f : -1.f) : 0.f;
            if (!cfg_.soft) return;
            // 3x3 평균으로 번지게 한 뒤, 표준편차를 1로 다시 맞춰요 (평균 0이라 사진 한 장으로는 여전히 구분 불가)
            std::vector<float> o = t;
            for (int pass = 0; pass < std::max(1, cfg_.softPasses); ++pass) {
                std::vector<float> nx(o.size(), 0.f);
                for (int y = 0; y < gh_; ++y)
                    for (int x = 0; x < gw_; ++x) {
                        float sum = 0; int n = 0;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx) {
                                int xx = x + dx, yy = y + dy;
                                if (xx < 0 || yy < 0 || xx >= gw_ || yy >= gh_) continue;
                                sum += o[static_cast<size_t>(yy) * gw_ + xx]; ++n;
                            }
                        nx[static_cast<size_t>(y) * gw_ + x] = sum / n;
                    }
                o.swap(nx);
            }
            double m = 0, v2 = 0;
            for (float v : o) m += v;
            m /= o.size();
            for (float v : o) v2 += (v - m) * (v - m);
            const float sd = static_cast<float>(std::sqrt(v2 / o.size()) + 1e-9);
            for (size_t i = 0; i < t.size(); ++i) t[i] = (o[i] - static_cast<float>(m)) / sd;
        };
        fill(tin_);
        fill(tout_);
    }

public:
    int width() const override { return w_; }
    int height() const override { return h_; }
    double refreshHz() const override { return cfg_.hz; }
    const DisplayConfig& config() const { return cfg_; }
    void setMode(Protection m) { cfg_.mode = m; }
    const std::string& real() const { return real_; }
    const std::string& fake() const { return fake_; }

    // 주사율 hz 화면에서 k번째 새로고침의 y번째 줄 그리기
    void rowAt(long k, int y, float* out) const override {
        if (cfg_.mode == Protection::Off) {
            for (int x = 0; x < w_; ++x) out[x] = maskReal_.at(x, y) ? 70.f : 128.f;
            return;
        }
        if (cfg_.mode == Protection::DecoyDominant) {
            // 실제 글자는 늘 같은 진하기로 표시, 미끼 글자는 새로고침마다 밝기 부호가 뒤집힘
            // 사람 눈: 두 장의 평균 = 실제 글자만 보임 / 카메라 한 장: 미끼 글자가 더 강하게 찍힘
            const float s = ((k % 2 + 2) % 2 == 0) ? 1.f : -1.f;
            const float ra = static_cast<float>(cfg_.realAmp * 255.0), fa = static_cast<float>(cfg_.decoyAmp * 255.0);
            for (int x = 0; x < w_; ++x) {
                float v = 128.f - ra * maskReal_.at(x, y) - s * fa * maskFake_.at(x, y);
                out[x] = v < 0 ? 0 : (v > 255 ? 255 : v);
            }
            return;
        }
        const long off = static_cast<long>(std::floor(k / cfg_.hz * cfg_.speed));
        const int b = cfg_.block;
        const int yi = mod(floorDiv(y - off, b), gh_);
        const int yo = cfg_.secure ? mod(floorDiv(y + off / 2, b), gh_) : mod(y / b, gh_);
        const bool decoy = cfg_.mode == Protection::MotionDecoy;
        const float s = (decoy && ((k % 2 + 2) % 2 == 0)) ? 1.f : -1.f;
        const float tex = static_cast<float>(cfg_.texAmp * 255.0);
        const float dec = decoy ? static_cast<float>(cfg_.decoyAmp * 255.0) : 0.f;
        for (int x = 0; x < w_; ++x) {
            const int xb = x / b;
            const float t = maskReal_.at(x, y) ? tin_[static_cast<size_t>(yi) * gw_ + xb]
                                             : tout_[static_cast<size_t>(yo) * gw_ + xb];
            float v = 128.f + t * tex - s * dec * maskFake_.at(x, y);
            out[x] = v < 0 ? 0 : (v > 255 ? 255 : v);
        }
    }

    Image frame(long k) const {
        Image im(w_, h_);
        for (int y = 0; y < h_; ++y) rowAt(k, y, im.row(y));
        return im;
    }

private:
    static int floorDiv(long a, int b) { return static_cast<int>(a >= 0 ? a / b : -((-a + b - 1) / b)); }
    static int mod(int a, int n) { return ((a % n) + n) % n; }

    DisplayConfig cfg_;
    std::string real_, fake_;
    Mask maskReal_, maskFake_;
    int w_, h_, gw_, gh_;
    std::vector<float> tin_, tout_;
};
