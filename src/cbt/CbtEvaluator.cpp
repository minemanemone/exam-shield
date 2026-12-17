#include "cbt/CbtEvaluator.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

using cbt::gray;
using cbt::setGray;

namespace {

// 배경보다 이만큼 이상 어두우면 획으로 봄
constexpr int kStrokeMargin = 5;

const double kNoValue = std::numeric_limits<double>::quiet_NaN();

using Pixels = std::vector<std::pair<int, int>>;

double meanOf(const Pixels& px, const Image& frame) {
    if (px.empty()) return kNoValue;
    double sum = 0;
    for (const auto& [x, y] : px) sum += gray(frame, x, y);
    return sum / static_cast<double>(px.size());
}

double meanOfAverage(const Pixels& px, const Image& a, const Image& b) {
    if (px.empty()) return kNoValue;
    double sum = 0;
    for (const auto& [x, y] : px) sum += (gray(a, x, y) + gray(b, x, y)) / 2.0;
    return sum / static_cast<double>(px.size());
}

}  // namespace

LeakReport CbtEvaluator::measure(const FramePair& f, int contrast) {
    const Image& real = f.real;
    const int w = real.width();
    const int h = real.height();
    if (f.a.width() != w || f.b.width() != w || f.a.height() != h || f.b.height() != h)
        throw std::invalid_argument("A, B, 진짜 글의 크기가 다릅니다");

    LeakReport r;
    r.hasDecoy = !f.decoy.empty();
    const int threshold = cbt::kBackground - kStrokeMargin;

    // 픽셀을 세 무리로 나눔: 진짜 글에만 획 / 가짜 글에만 획 / 둘 다 빈 배경
    Pixels realOnly, decoyOnly, plain;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const bool isReal = gray(real, x, y) < threshold;
            const bool isDecoy = r.hasDecoy && gray(f.decoy, x, y) < threshold;
            if (isReal && !isDecoy) realOnly.emplace_back(x, y);
            else if (isDecoy && !isReal) decoyOnly.emplace_back(x, y);
            else if (!isReal && !isDecoy) plain.emplace_back(x, y);

            const double avg = (gray(f.a, x, y) + gray(f.b, x, y)) / 2.0;
            r.maxAverageError = std::max(r.maxAverageError, std::fabs(avg - gray(real, x, y)));
        }
    }

    // "보이는 정도" = 배경 평균 - 획 평균, 진하기 대비 비율
    auto visible = [&](double strokeMean, double plainMean) {
        return (plainMean - strokeMean) / static_cast<double>(contrast);
    };
    r.realInA = visible(meanOf(realOnly, f.a), meanOf(plain, f.a));
    r.realInB = visible(meanOf(realOnly, f.b), meanOf(plain, f.b));
    r.realInHuman = visible(meanOfAverage(realOnly, f.a, f.b), meanOfAverage(plain, f.a, f.b));
    r.decoyInA = r.hasDecoy ? visible(meanOf(decoyOnly, f.a), meanOf(plain, f.a)) : kNoValue;
    r.decoyInB = r.hasDecoy ? visible(meanOf(decoyOnly, f.b), meanOf(plain, f.b)) : kNoValue;
    return r;
}

Image CbtEvaluator::average(const Image& a, const Image& b) {
    if (a.width() != b.width() || a.height() != b.height())
        throw std::invalid_argument("두 장의 크기가 다릅니다");
    Image out(a.width(), a.height());
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            for (int c = 0; c < 3; ++c)
                out.set(x, y, c, static_cast<uint8_t>((a.get(x, y, c) + b.get(x, y, c) + 1) / 2));
    return out;
}

bool CbtEvaluator::stampMarkers(FramePair& f) {
    const int size = 70, pad = 22;
    const int w = f.a.width(), h = f.a.height();
    if (w < 2 * size + 3 * pad || h < size + 2 * pad) return false;

    auto box = [&](Image& img, int x0, int value) {
        for (int y = pad; y < pad + size; ++y)
            for (int x = x0; x < x0 + size; ++x) setGray(img, x, y, value);
    };
    const int right = w - size - pad;
    const int left = w - 2 * size - 2 * pad;
    box(f.a, left, 127);  // 기준: 두 장 모두 회색 → 평균 127.5
    box(f.b, left, 128);
    box(f.a, right, 0);   // 교대: 검정 ↔ 흰색 → 평균은 똑같이 127.5
    box(f.b, right, 255);
    return true;
}
