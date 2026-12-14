#pragma once
// display.h — 움직임으로 정의된 글자(random-dot kinematogram) 생성 엔진
//
// 원리: 글자 마스크 안쪽의 점들만 아래로 흐르고, 바깥 점들은 가만히 있다.
// 안팎 모두 같은 분포(±texAmp 이진 블록 잡음)라서 한 프레임만 보면 구별되지 않는다.
// 안쪽 이동은 블록 단위로만 일어나므로(blockStep) 안팎의 격자 위상도 항상 같다.
#include "glyph.h"
#include "image.h"

#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

// 글자 바깥(배경)의 움직임
//   Static   정지: 눈이 가장 편함. 그러나 여러 장 평균/차분에서 안쪽만 변하므로 글자가 드러남
//   Twinkle  반짝임: 안쪽이 한 칸 흐를 때마다 바깥 점은 새 무작위 값으로 바뀜.
//            모든 픽셀의 시간 통계가 안팎에서 같아져 평균·차분·번짐 공격이 막힘. 남는 단서는 '안쪽의 일관된 아래 방향 움직임'뿐
//   Opposite 반대 방향 이동: 시간 통계는 같지만 화면 전체가 움직여 어지러울 수 있음
enum class Background { Static, Twinkle, Opposite };

inline const char* backgroundName(Background b) {
    switch (b) {
        case Background::Static: return "배경정지";
        case Background::Twinkle: return "배경반짝임";
        case Background::Opposite: return "배경반대이동";
    }
    return "?";
}

enum class Protection {
    None,    // 보호 없음: 평범한 검은 글자 (기준선 측정용)
    Motion,  // 움직임 글자
};

// 확정 설계값이 기본값이다. 바꾸는 것은 비교 실험에서만.
struct DisplayConfig {
    double hz = 120.0;        // 화면 주사율
    double speed = 40.0;      // 안쪽 점 흐름 속도 (px/초), 40 이하 유지
    double texAmp = 0.30;     // 점 대비 (0.5 ± texAmp)
    int block = 2;            // 점(블록) 크기 px, 최소 2
    bool soft = false;        // 부드러운 질감 (금지: 경계 이음새 누출)
    bool blockStep = true;    // 블록 단위로만 이동 (격자 위상 누출 방지)
    Background background = Background::Static;  // 바깥 배경 (설계값: 정지)
    bool decoy = false;       // 미끼 깜빡임 (기본 off)
    double decoyAmp = 0.10;
    int scale = 16;           // 폰트 1픽셀 = scale px (16~20)
    int margin = 24;          // 값 창 여백 px
    int maxChars = glyph::kDefaultMaxChars;
    Protection protection = Protection::Motion;
    uint32_t seed = 1;

    int alignUp(int v) const {
        const int b = block > 0 ? block : 1;
        return (v + b - 1) / b * b;
    }
    int alignDown(int v) const {
        const int b = block > 0 ? block : 1;
        return v / b * b;
    }
    int windowWidth() const { return alignUp(glyph::textWidth(maxChars) * scale + 2 * margin); }
    int windowHeight() const { return alignUp(glyph::kH * scale + 2 * margin); }
    // 글자 획 하나의 굵기가 점 몇 개인가
    double dotsPerStroke() const { return block > 0 ? static_cast<double>(scale) / block : 0.0; }

    std::string describe() const {
        std::ostringstream s;
        s << "hz=" << hz << " speed=" << speed << "px/s texAmp=" << texAmp << " block=" << block
          << " scale=" << scale << " (획=" << dotsPerStroke() << "점)"
          << (soft ? " soft" : " hard") << (blockStep ? " 블록단위이동" : " 픽셀단위이동")
          << " " << backgroundName(background) << (decoy ? " 미끼on" : " 미끼off");
        return s.str();
    }

    // 설계 규칙 위반 경고 (비교 실험용 설정은 경고가 나오는 것이 정상)
    std::vector<std::string> validate() const {
        std::vector<std::string> w;
        if (speed > 40.0) w.push_back("속도가 40px/s를 넘음: 사진 한 장 번짐 분석에 약해짐");
        if (block < 2) w.push_back("점 크기 2px 미만: 눈이 아픔");
        if (soft) w.push_back("soft 질감: 경계 이음새로 글자가 샘");
        if (!blockStep) w.push_back("픽셀 단위 이동: 격자 위상으로 글자가 샘");
        if (background == Background::Opposite) w.push_back("배경 이동: 어지러울 수 있음");
        if (background == Background::Twinkle) w.push_back("배경 반짝임: 깜빡임이 눈에 거슬릴 수 있음 (사용자 실험 필요)");
        if (decoy) w.push_back("미끼 on: 깜빡임, 롤링셔터에서 불안정");
        if (scale < 16 || scale > 20) w.push_back("글자 스케일이 16~20 범위 밖");
        if (dotsPerStroke() < 5.0) w.push_back("획 굵기가 점 5개 미만: 사람이 읽기 어려움");
        return w;
    }
};

namespace noise {
inline uint32_t mix32(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
}
// 무한 격자 위의 결정적 난수 (layer, x, y) -> 32비트
inline uint32_t hash4(uint32_t seed, uint32_t layer, int32_t x, int32_t y) {
    return mix32((seed * 0x9E3779B1U) ^
                 mix32((layer * 0x85EBCA77U) ^
                       mix32(static_cast<uint32_t>(x) * 0xC2B2AE3DU ^ mix32(static_cast<uint32_t>(y) + 0x27D4EB2FU))));
}
inline int floorDiv(int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }
}  // namespace noise

// 값 창 전체 크기의 마스크: 글자를 창 가운데(블록 격자에 맞춰) 놓는다.
// 공격자(Reader)도 이 배치를 안다고 가정한다 (공격자에게 가장 유리한 가정).
inline Mask layoutMask(const DisplayConfig& cfg, const std::string& text) {
    const int W = cfg.windowWidth(), H = cfg.windowHeight();
    Mask full(W, H);
    const Mask tight = makeMask(text, cfg.scale, cfg.maxChars);
    const int x0 = cfg.alignDown((W - tight.w) / 2);
    const int y0 = cfg.alignDown((H - tight.h) / 2);
    for (int y = 0; y < tight.h; ++y)
        for (int x = 0; x < tight.w; ++x)
            if (tight.at(x, y)) full.set(x0 + x, y0 + y, true);
    return full;
}

class MotionDisplay {
public:
    MotionDisplay(const DisplayConfig& cfg, const std::string& value, const std::string& decoyValue = "")
        : cfg_(cfg), value_(glyph::normalize(value)), decoyValue_(glyph::normalize(decoyValue)) {
        if (cfg_.block < 1) cfg_.block = 1;
        mask_ = layoutMask(cfg_, value_);
        if (!decoyValue_.empty() && glyph::isProtectableValue(decoyValue_, cfg_.maxChars))
            decoyMask_ = layoutMask(cfg_, decoyValue_);
    }

    const DisplayConfig& config() const { return cfg_; }
    const std::string& value() const { return value_; }
    const Mask& mask() const { return mask_; }
    int width() const { return mask_.w; }
    int height() const { return mask_.h; }

    long frameIndex(double t) const { return static_cast<long>(std::floor(t * cfg_.hz + 1e-9)); }
    Image frameAt(double t) const { return frame(frameIndex(t)); }

    // k번째 화면 프레임 (값 0..1)
    Image frame(long k) const {
        const int W = width(), H = height();
        Image img(W, H);
        if (cfg_.protection == Protection::None) {
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) img.at(x, y) = mask_.at(x, y) ? 0.15f : 0.85f;
            return img;
        }
        const double t = static_cast<double>(k) / cfg_.hz;
        const double offset = cfg_.speed * t;  // 안쪽이 아래로 흐른 거리
        const float amp = static_cast<float>(cfg_.texAmp);
        const int b = cfg_.block;
        const long tick = static_cast<long>(std::floor(offset / b));  // 안쪽이 한 칸 흐른 횟수

        if (!cfg_.soft) {
            int off;
            if (cfg_.blockStep)
                off = static_cast<int>(std::floor(offset / b)) * b;
            else
                off = static_cast<int>(std::floor(offset + 0.5));
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    const bool in = mask_.at(x, y);
                    uint32_t bit;
                    if (in) {
                        bit = noise::hash4(cfg_.seed, 1U, x / b, noise::floorDiv(y - off, b)) & 1U;
                    } else if (cfg_.background == Background::Twinkle) {
                        bit = noise::hash4(twinkleSeed(tick), 2U, x / b, noise::floorDiv(y, b)) & 1U;
                    } else {
                        const int ty = cfg_.background == Background::Opposite ? y + off : y;
                        bit = noise::hash4(cfg_.seed, 2U, x / b, noise::floorDiv(ty, b)) & 1U;
                    }
                    img.at(x, y) = 0.5f + (bit ? amp : -amp);
                }
        } else {
            // 부드러운 값 잡음 (격자 간격 4*block, 이동도 연속)
            const double L = 4.0 * b;
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    const bool in = mask_.at(x, y);
                    const double ty = in ? y - offset : (cfg_.background == Background::Opposite ? y + offset : y);
                    const double s = (!in && cfg_.background == Background::Twinkle)
                                         ? smoothSeeded(twinkleSeed(tick), 2U, x / L, ty / L)
                                         : smooth(in ? 1U : 2U, x / L, ty / L);
                    img.at(x, y) = std::clamp(0.5f + amp * 1.7f * static_cast<float>(s), 0.0f, 1.0f);
                }
        }

        if (cfg_.decoy && decoyMask_.w > 0) {
            // 짝수/홀수 프레임에 밝기를 번갈아 더한다: 눈에는 평균 0, 짧은 노출 사진에는 미끼가 찍힘
            const float d = static_cast<float>(((k % 2) + 2) % 2 == 0 ? cfg_.decoyAmp : -cfg_.decoyAmp);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    if (decoyMask_.at(x, y)) img.at(x, y) = std::clamp(img.at(x, y) + d, 0.0f, 1.0f);
        }
        return img;
    }

private:
    DisplayConfig cfg_;
    std::string value_, decoyValue_;
    Mask mask_, decoyMask_;

    uint32_t twinkleSeed(long tick) const {
        return noise::mix32(cfg_.seed ^ noise::mix32(static_cast<uint32_t>(tick) * 0x9E3779B1U + 0x632BE5ABU));
    }
    double lattice(uint32_t seed, uint32_t layer, int x, int y) const {
        return (noise::hash4(seed, layer, x, y) & 0xFFFFU) / 32767.5 - 1.0;
    }
    double smooth(uint32_t layer, double fx, double fy) const { return smoothSeeded(cfg_.seed, layer, fx, fy); }
    double smoothSeeded(uint32_t seed, uint32_t layer, double fx, double fy) const {
        const int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
        double tx = fx - x0, ty = fy - y0;
        tx = tx * tx * (3 - 2 * tx);
        ty = ty * ty * (3 - 2 * ty);
        const double a = lattice(seed, layer, x0, y0), b = lattice(seed, layer, x0 + 1, y0);
        const double c = lattice(seed, layer, x0, y0 + 1), d = lattice(seed, layer, x0 + 1, y0 + 1);
        return (a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty;
    }
};
