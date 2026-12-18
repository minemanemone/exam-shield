// display.h - 움직임 글자(random-dot kinematogram) + 미끼 깜빡임 화면 (보호 화면)
//
// 원리: 글자 마스크 안쪽의 점들만 아래로 흐르고, 바깥 점들은 가만히 있어요.
// 안팎 모두 같은 분포(±texAmp 이진 블록 잡음)라서 사진 한 장만 보면 구별되지 않아요.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include "glyph.h"
#include "image.h"
#include "source.h"

enum class Protection { Off, MotionOnly, MotionDecoy, DecoyDominant };

// 글자 바깥(배경)의 움직임
//   Static   정지: 눈이 가장 편해요. 그러나 여러 장 평균/차분에서 안쪽만 변하므로 글자가 드러나요
//   Twinkle  반짝임: 안쪽이 한 칸 흐를 때마다 바깥 점은 새 무작위 값으로 바뀌어요.
//            모든 픽셀의 시간 통계가 안팎에서 같아져 평균·차분·번짐 공격이 막혀요.
//            남는 단서는 '안쪽의 일관된 아래 방향 움직임'뿐이에요
//   Opposite 반대 방향 이동: 시간 통계는 같지만 화면 전체가 움직여 어지러울 수 있어요
enum class Background { Static, Twinkle, Opposite };

inline const char* backgroundName(Background b) {
    switch (b) {
        case Background::Static: return "배경정지";
        case Background::Twinkle: return "배경반짝임";
        case Background::Opposite: return "배경반대이동";
    }
    return "?";
}

// 글자 한 칸의 기본 크기(px). 획 두께가 점 몇 개 폭인지를 정해요
inline constexpr int kDefaultGlyphScale = 12;

// 무한 격자 위의 결정적 난수: 같은 (seed, layer, x, y)면 언제나 같은 값
namespace mdnoise {
inline uint32_t mix32(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
}
inline uint32_t hash4(uint32_t seed, uint32_t layer, int32_t x, int32_t y) {
    return mix32((seed * 0x9E3779B1U) ^
                 mix32((layer * 0x85EBCA77U) ^
                       mix32(static_cast<uint32_t>(x) * 0xC2B2AE3DU ^
                             mix32(static_cast<uint32_t>(y) + 0x27D4EB2FU))));
}
}  // namespace mdnoise

struct DisplayConfig {
    double hz = 120;        // 화면 주사율
    double speed = 40;      // 점이 움직이는 속도 (px/초) - 느릴수록 눈이 편해요
    double texAmp = 0.30;   // 점 진하기 (0~1) - 낮을수록 눈이 편해요
    double decoyAmp = 0.40; // 미끼 진하기 (0~1)
    int block = 2;          // 점 한 칸 크기 (px) - 글자 획 두께의 1/5~1/6이 읽기 좋아요
    double realAmp = 0.25;  // (미끼 우세 모드) 사람이 읽는 실제 글자의 진하기
    double density = 1.0;   // 점이 있는 칸의 비율 (1.0이면 전부, 낮추면 듬성듬성)
    int softPasses = 1;     // 번지게 하는 횟수: 클수록 구름처럼 몽글몽글한 큰 덩어리가 돼요
    bool soft = false;      // 점을 번지게 하면 글자 윤곽이 사진에 드러나요(경계 자국). 보안 때문에 끔
    bool blockStep = true;  // 점 한 칸 단위로만 이동. 끄면 안팎의 격자 위상이 어긋나 글자가 새어나가요
    Background background = Background::Static;
    Protection mode = Protection::MotionDecoy;

    // 글자 획 하나의 굵기가 점 몇 개인가 (5개 미만이면 사람이 읽기 어려워요)
    double dotsPerStroke(int scale = kDefaultGlyphScale) const {
        return block > 0 ? static_cast<double>(scale) / block : 0.0;
    }

    std::string describe(int scale = kDefaultGlyphScale) const {
        std::ostringstream s;
        s << "hz=" << hz << " speed=" << speed << "px/s texAmp=" << texAmp << " block=" << block
          << " (획=" << dotsPerStroke(scale) << "점)" << (soft ? " soft" : " hard")
          << (blockStep ? " 블록단위이동" : " 픽셀단위이동") << " " << backgroundName(background);
        return s.str();
    }

    // 설계 규칙 위반 경고. 비교 실험용 설정에서는 경고가 나오는 것이 정상이에요
    std::vector<std::string> validate(int scale = kDefaultGlyphScale) const {
        std::vector<std::string> w;
        if (speed > 40.0) w.push_back("속도가 40px/s를 넘음: 사진 한 장 번짐 분석에 약해짐");
        if (block < 2) w.push_back("점 크기 2px 미만: 눈이 아픔");
        if (soft) w.push_back("soft 질감: 경계 이음새로 글자가 샘");
        if (!blockStep) w.push_back("픽셀 단위 이동: 격자 위상으로 글자가 샘");
        if (background == Background::Opposite) w.push_back("배경 반대 이동: 어지러울 수 있음");
        if (background == Background::Twinkle) w.push_back("배경 반짝임: 깜빡임이 눈에 거슬릴 수 있음 (사용자 실험 필요)");
        if (mode == Protection::MotionDecoy || mode == Protection::DecoyDominant)
            w.push_back("미끼 on: 깜빡임, 롤링셔터에서 불안정");
        if (dotsPerStroke(scale) < 5.0) w.push_back("획 굵기가 점 5개 미만: 사람이 읽기 어려움");
        return w;
    }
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
        seed_ = static_cast<uint32_t>(seed);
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
        const int b = cfg_.block;
        const double dist = k / cfg_.hz * cfg_.speed;      // 안쪽이 아래로 흐른 거리(px)
        const long tick = static_cast<long>(std::floor(dist / b));  // 안쪽이 한 칸 흐른 횟수
        // 한 칸(block) 단위로만 움직여야 안팎의 격자 위상이 항상 같다.
        // 픽셀 단위로 움직이면 위상 차이만으로 글자 영역이 드러난다(측정: 한 장에 85~98% 누출).
        const long off = cfg_.blockStep ? tick * b : static_cast<long>(std::floor(dist + 0.5));
        const int yi = mod(floorDiv(y - off, b), gh_);
        const int yb = floorDiv(y, b);
        // 배경: 정지 / 반대 방향 이동 / 반짝임(매 칸마다 새 무작위 값)
        const int yo = cfg_.background == Background::Opposite ? mod(floorDiv(y + off, b), gh_) : mod(yb, gh_);
        const bool twinkle = cfg_.background == Background::Twinkle;
        const bool decoy = cfg_.mode == Protection::MotionDecoy;
        const float s = (decoy && ((k % 2 + 2) % 2 == 0)) ? 1.f : -1.f;
        const float tex = static_cast<float>(cfg_.texAmp * 255.0);
        const float dec = decoy ? static_cast<float>(cfg_.decoyAmp * 255.0) : 0.f;
        for (int x = 0; x < w_; ++x) {
            const int xb = x / b;
            float t;
            if (maskReal_.at(x, y)) {
                t = tin_[static_cast<size_t>(yi) * gw_ + xb];
            } else if (twinkle) {
                t = twinkleTex(tick, xb, yb);
            } else {
                t = tout_[static_cast<size_t>(yo) * gw_ + xb];
            }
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

    // 반짝임 배경의 점 한 칸: 칸이 한 번 흐를 때마다(tick) 새로 뽑는다.
    // 미리 만들어 둔 tout_ 대신 해시를 쓰는 이유 — 칸마다 서로 독립이어야
    // 프레임 차분에 아무 구조도 남지 않는다 (통째로 밀면 구조가 남는다).
    // shortcut: soft 질감일 때는 ±1 이진값이라 번짐 분포와 다르다.
    //           soft 는 경계 누출 때문에 설계상 금지라 그대로 둠. 쓸 일이 생기면 번짐도 해시로 포팅할 것
    float twinkleTex(long tick, int xb, int yb) const {
        const uint32_t h = mdnoise::hash4(seed_ ^ mdnoise::mix32(static_cast<uint32_t>(tick) * 0x9E3779B1U), 2U, xb, yb);
        if (cfg_.density < 1.0 && (h >> 8) / 16777216.0 >= cfg_.density) return 0.f;
        return (h & 1U) ? 1.f : -1.f;
    }

    DisplayConfig cfg_;
    std::string real_, fake_;
    Mask maskReal_, maskFake_;
    int w_, h_, gw_, gh_;
    uint32_t seed_ = 1;
    std::vector<float> tin_, tout_;
};
