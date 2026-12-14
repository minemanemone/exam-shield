#pragma once
// camera.h — 카메라 모델(롤링셔터, 노출, 블러, 잡음, JPEG)과 템플릿 매칭 판독기
//
// 공격자에게 유리한 가정을 쓴다:
//   - 사진이 화면 픽셀과 1:1로 정확히 맞춰져 있다 (원근·초점 문제 없음)
//   - 공격자는 폰트, 글자 위치, 후보 4개를 모두 안다
// 그래서 여기서 막히면 실제로는 더 잘 막힐 가능성이 높고, 여기서 뚫리면 실제로도 위험하다.
#include "display.h"
#include "image.h"

#include <array>
#include <cmath>
#include <random>
#include <string>
#include <vector>

struct CameraConfig {
    double exposure = 1.0 / 125.0;  // 노출 시간 (초)
    double readout = 0.025;         // 롤링셔터 읽기 시간 (위→아래, 초)
    bool blur = true;               // 3x3 광학 블러
    double noiseSigma = 5.0;        // 센서 잡음 (0..255 단위)
    bool jpeg = true;
    int jpegQuality = 75;
    int jpegUpscale = 2;            // 2배 확대 후 JPEG (휴대폰 사진은 화면보다 해상도가 높음)
};

namespace jpeg {
// JPEG의 손실 단계만 흉내 낸다: 8x8 DCT → 양자화 → 역양자화 → 역DCT (휘도만)
inline Image roundTrip(const Image& img255, int quality) {
    static const int kLuma[64] = {16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,
                                  14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
                                  18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,
                                  49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};
    quality = std::clamp(quality, 1, 100);
    const int sc = quality < 50 ? 5000 / quality : 200 - quality * 2;
    std::array<float, 64> q{};
    for (int i = 0; i < 64; ++i) q[static_cast<size_t>(i)] = static_cast<float>(std::clamp((kLuma[i] * sc + 50) / 100, 1, 255));

    static std::array<float, 64> C = [] {
        std::array<float, 64> c{};
        const double pi = std::acos(-1.0);
        for (int u = 0; u < 8; ++u)
            for (int x = 0; x < 8; ++x) {
                const double a = (u == 0) ? std::sqrt(1.0 / 8.0) : std::sqrt(2.0 / 8.0);
                c[static_cast<size_t>(u * 8 + x)] = static_cast<float>(a * std::cos((2 * x + 1) * u * pi / 16.0));
            }
        return c;
    }();

    const int W = img255.width(), H = img255.height();
    Image out(W, H);
    float blk[64], tmp[64], F[64];
    for (int by = 0; by < H; by += 8)
        for (int bx = 0; bx < W; bx += 8) {
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x) blk[y * 8 + x] = img255.clampedAt(bx + x, by + y) - 128.0f;
            // 정방향: F = C * blk * C^T
            for (int u = 0; u < 8; ++u)
                for (int x = 0; x < 8; ++x) {
                    float s = 0;
                    for (int y = 0; y < 8; ++y) s += C[static_cast<size_t>(u * 8 + y)] * blk[y * 8 + x];
                    tmp[u * 8 + x] = s;
                }
            for (int u = 0; u < 8; ++u)
                for (int v = 0; v < 8; ++v) {
                    float s = 0;
                    for (int x = 0; x < 8; ++x) s += tmp[u * 8 + x] * C[static_cast<size_t>(v * 8 + x)];
                    const float qq = q[static_cast<size_t>(u * 8 + v)];
                    F[u * 8 + v] = std::round(s / qq) * qq;
                }
            // 역방향: blk = C^T * F * C
            for (int y = 0; y < 8; ++y)
                for (int v = 0; v < 8; ++v) {
                    float s = 0;
                    for (int u = 0; u < 8; ++u) s += C[static_cast<size_t>(u * 8 + y)] * F[u * 8 + v];
                    tmp[y * 8 + v] = s;
                }
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x) {
                    if (by + y >= H || bx + x >= W) continue;
                    float s = 0;
                    for (int v = 0; v < 8; ++v) s += tmp[y * 8 + v] * C[static_cast<size_t>(v * 8 + x)];
                    out.at(bx + x, by + y) = std::clamp(s + 128.0f, 0.0f, 255.0f);
                }
        }
    return out;
}
}  // namespace jpeg

class CameraModel {
public:
    explicit CameraModel(CameraConfig c = {}) : cfg_(c) {}
    const CameraConfig& config() const { return cfg_; }

    // t0에 셔터를 누른 사진 한 장 (값 0..255, 화면과 같은 크기)
    Image capture(const MotionDisplay& d, double t0, std::mt19937& rng) const {
        const int W = d.width(), H = d.height();
        const double hz = d.config().hz;
        const double E = std::max(cfg_.exposure, 1e-6);
        const long k0 = static_cast<long>(std::floor(t0 * hz));
        const long k1 = static_cast<long>(std::floor((t0 + cfg_.readout + E) * hz));
        std::vector<Image> frames;
        frames.reserve(static_cast<size_t>(k1 - k0 + 1));
        for (long k = k0; k <= k1; ++k) frames.push_back(d.frame(k));

        Image out(W, H);
        for (int y = 0; y < H; ++y) {
            const double ts = t0 + cfg_.readout * static_cast<double>(y) / H;  // 이 줄의 노출 시작
            const double te = ts + E;
            float* dst = out.row(y);
            for (long k = k0; k <= k1; ++k) {
                const double fs = static_cast<double>(k) / hz, fe = static_cast<double>(k + 1) / hz;
                const double ov = std::min(te, fe) - std::max(ts, fs);
                if (ov <= 0) continue;
                const float w = static_cast<float>(ov / E);
                const float* src = frames[static_cast<size_t>(k - k0)].row(y);
                for (int x = 0; x < W; ++x) dst[x] += w * src[x];
            }
        }
        out *= 255.0f;
        if (cfg_.blur) out = out.blur3();
        if (cfg_.noiseSigma > 0) {
            std::normal_distribution<float> n(0.0f, static_cast<float>(cfg_.noiseSigma));
            for (size_t i = 0; i < out.size(); ++i) out[i] += n(rng);
        }
        out.clampValues(0.0f, 255.0f);
        if (cfg_.jpeg) {
            const int f = std::max(1, cfg_.jpegUpscale);
            out = jpeg::roundTrip(out.scaled(f), cfg_.jpegQuality).downscaled(f);
            out.clampValues(0.0f, 255.0f);
        }
        return out;
    }

private:
    CameraConfig cfg_;
};

// 공격자가 사진에서 뽑는 특징 지도. 글자 모양이 특징 지도에 드러나면 판독된다.
enum class Feature {
    Intensity,      // 밝기 (사람/일반 AI가 보는 것)
    LocalVariance,  // 국소 대비: 번짐이나 여러 장 평균으로 안쪽 대비가 줄면 드러남
    EdgeSeam,       // 경계 이음새: 안팎 경계의 기울기
    GridPhase,      // 격자 위상: 블록 경계가 짝수/홀수 줄 중 어디에 있나
    MotionBlur,     // 방향성 번짐: 세로 기울기만 약해짐
    TemporalDiff,   // 여러 프레임 차이 (움직임 에너지)
    MotionCorr,     // 움직임 상관: 앞 사진을 아래로 d 만큼 민 것과 뒤 사진이 닮은 곳 (방향·거리를 아는 공격자)
};

inline const char* featureName(Feature f) {
    switch (f) {
        case Feature::Intensity: return "밝기";
        case Feature::LocalVariance: return "국소대비";
        case Feature::EdgeSeam: return "경계이음새";
        case Feature::GridPhase: return "격자위상";
        case Feature::MotionBlur: return "방향성번짐";
        case Feature::TemporalDiff: return "프레임차분";
        case Feature::MotionCorr: return "움직임상관";
    }
    return "?";
}

namespace features {

inline Image gradX(const Image& I) {
    Image g(I.width(), I.height());
    for (int y = 0; y < I.height(); ++y)
        for (int x = 0; x < I.width(); ++x) g.at(x, y) = I.clampedAt(x + 1, y) - I.at(x, y);
    return g;
}
inline Image gradY(const Image& I) {
    Image g(I.width(), I.height());
    for (int y = 0; y < I.height(); ++y)
        for (int x = 0; x < I.width(); ++x) g.at(x, y) = I.clampedAt(x, y + 1) - I.at(x, y);
    return g;
}

inline Image compute(Feature f, const Image& I) {
    switch (f) {
        case Feature::Intensity:
            return I.boxBlur(3);
        case Feature::LocalVariance: {
            const Image d = I - I.boxBlur(2);
            return d.squared().boxBlur(4);
        }
        case Feature::EdgeSeam: {
            Image g = gradX(I).absolute();
            g += gradY(I).absolute();
            return g.boxBlur(1);
        }
        case Feature::GridPhase: {
            Image d = gradY(I).squared();
            for (int y = 0; y < d.height(); ++y)
                if (y % 2) {
                    float* r = d.row(y);
                    for (int x = 0; x < d.width(); ++x) r[x] = -r[x];
                }
            return d.boxBlur(4);
        }
        case Feature::MotionBlur: {
            Image gx = gradX(I).squared();
            gx -= gradY(I).squared();
            return gx.boxBlur(4);
        }
        case Feature::TemporalDiff:
        case Feature::MotionCorr:
            return I;  // 사진 한 장으로는 의미 없음
    }
    return I;
}

inline Image average(const std::vector<Image>& v) {
    Image s(v.front().width(), v.front().height());
    for (const Image& i : v) s += i;
    s *= 1.0f / static_cast<float>(v.size());
    return s;
}

inline Image temporalDiff(const std::vector<Image>& v) {
    Image s(v.front().width(), v.front().height());
    for (size_t i = 1; i < v.size(); ++i) s += (v[i] - v[i - 1]).absolute();
    return s.boxBlur(2);
}

// 연속한 사진 쌍마다 b(x,y) * a(x, y-shift) 의 국소 평균 (평균을 뺀 값).
// 안쪽 점이 shift 만큼 아래로 흘렀다면 안쪽에서만 양의 상관이 나온다.
inline Image motionCorr(const std::vector<Image>& v, int shift) {
    Image s(v.front().width(), v.front().height());
    for (size_t i = 1; i < v.size(); ++i) {
        const Image& a = v[i - 1];
        const Image& b = v[i];
        const float ma = static_cast<float>(a.mean()), mb = static_cast<float>(b.mean());
        for (int y = 0; y < s.height(); ++y)
            for (int x = 0; x < s.width(); ++x) {
                const int ys = y - shift;
                if (ys < 0 || ys >= s.height()) continue;
                s.at(x, y) += (b.at(x, y) - mb) * (a.at(x, ys) - ma);
            }
    }
    return s.boxBlur(4);
}

}  // namespace features

// 후보 값 중 특징 지도와 가장 잘 맞는 것을 고른다 (정규화 상관의 절댓값).
class Reader {
public:
    explicit Reader(const DisplayConfig& geometry) : cfg_(geometry) {}

    Image templateFor(const std::string& value, bool edge) const {
        const Mask m = layoutMask(cfg_, value);
        Image t(m.w, m.h);
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x) t.at(x, y) = m.at(x, y) ? 1.0f : 0.0f;
        if (!edge) return t;
        Image e(m.w, m.h);
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x)
                e.at(x, y) = std::fabs(t.clampedAt(x + 1, y) - t.at(x, y)) + std::fabs(t.clampedAt(x, y + 1) - t.at(x, y));
        return e.blur3();
    }

    double score(const Image& feature, const Image& tmpl) const {
        const double mt = tmpl.mean();
        double num = 0, den = 0;
        for (size_t i = 0; i < tmpl.size(); ++i) {
            const double t = tmpl[i] - mt;
            num += feature[i] * t;
            den += t * t;
        }
        return den > 0 ? std::fabs(num) / std::sqrt(den) : 0.0;
    }

    int choose(const Image& feature, const std::vector<std::string>& candidates, bool edge, std::mt19937& rng) const {
        double best = -1;
        std::vector<int> ties;
        for (size_t i = 0; i < candidates.size(); ++i) {
            const double s = score(feature, templateFor(candidates[i], edge));
            if (s > best * (1 + 1e-9) + 1e-12) {
                best = s;
                ties.assign(1, static_cast<int>(i));
            } else if (std::fabs(s - best) <= 1e-9 * std::max(1.0, best)) {
                ties.push_back(static_cast<int>(i));
            }
        }
        if (ties.empty()) return 0;
        std::uniform_int_distribution<size_t> pick(0, ties.size() - 1);
        return ties[pick(rng)];
    }

private:
    DisplayConfig cfg_;
};
