// test_display.cpp - 움직임 글자 엔진 자체 점검 (외부 라이브러리 없음)
//
// 검사 대상은 gh-pages(초기 kinematogram) 에서 가져온 세 가지다.
//   1) blockStep : 점이 한 칸 단위로만 움직여서 안팎의 격자 위상이 항상 같은가
//   2) Twinkle   : 배경이 매 칸마다 새로 뽑히고, 평균이 0이라 사진 한 장에서 안팎이 구별되지 않는가
//   3) validate(): 설계 규칙을 어긴 설정에 경고가 나오는가
//
// 빌드: make test   (또는 g++ -std=c++17 -I src -o run_tests tests/test_display.cpp)
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "display.h"

namespace {
int g_fail = 0, g_pass = 0;

#define CHECK(cond)                                                                            \
    do {                                                                                       \
        if (cond) {                                                                            \
            ++g_pass;                                                                          \
        } else {                                                                               \
            ++g_fail;                                                                          \
            std::cout << "  실패: " << #cond << "  (" << __FILE__ << ":" << __LINE__ << ")\n"; \
        }                                                                                      \
    } while (0)

DisplayConfig baseConfig() {
    DisplayConfig dc;
    dc.mode = Protection::MotionOnly;  // 미끼는 끄고 점무늬만 본다
    dc.hz = 120;
    dc.speed = 40;
    dc.block = 2;
    dc.texAmp = 0.30;
    return dc;
}

// 한 프레임을 통째로 받아 마스크 안/밖 픽셀을 따로 모은다
struct Split {
    std::vector<float> inside, outside;
};
Split sample(const MotionDisplay& d, const Mask& m, long k) {
    Split s;
    std::vector<float> row(static_cast<size_t>(d.width()));
    for (int y = 0; y < d.height(); ++y) {
        d.rowAt(k, y, row.data());
        for (int x = 0; x < d.width(); ++x) (m.at(x, y) ? s.inside : s.outside).push_back(row[x]);
    }
    return s;
}
double mean(const std::vector<float>& v) {
    double m = 0;
    for (float x : v) m += x;
    return v.empty() ? 0 : m / v.size();
}

// --- 1) 블록 단위 이동: 격자 위상이 안팎에서 같아야 한다 ---------------------
// 위상이 어긋나면 "점 경계가 안쪽에서만 다른 자리에 생긴다"가 단서가 되어 사진 한 장으로 글자가 샌다.
// 블록 단위로만 움직이면 안쪽 무늬는 '통째로 정수 칸만큼' 밀린 것이라,
// 어떤 프레임이든 0번 프레임의 어떤 행과 정확히 같은 값을 갖는다.
void testBlockStepKeepsGridPhase() {
    std::cout << "1) 블록 단위 이동 — 격자 위상 유지\n";
    DisplayConfig dc = baseConfig();
    dc.blockStep = true;
    const Mask m = GlyphFont::makeMask("726", kDefaultGlyphScale, MotionDisplay::kMaxChars);
    MotionDisplay d("726", "591", dc, 7);

    std::vector<float> r0(static_cast<size_t>(d.width())), rk(static_cast<size_t>(d.width()));
    long comparedPx = 0, matchedPx = 0;
    for (long k : {30L, 61L, 97L}) {
        const long off = static_cast<long>(std::floor(k / dc.hz * dc.speed / dc.block)) * dc.block;
        if (off == 0) continue;
        for (int y = static_cast<int>(off); y < d.height(); ++y) {
            const int ys = y - static_cast<int>(off);
            d.rowAt(k, y, rk.data());
            d.rowAt(0, ys, r0.data());
            for (int x = 0; x < d.width(); ++x) {
                // 두 자리 모두 글자 안쪽인 픽셀만 비교 (안/밖 경계는 의미 없음)
                if (!m.at(x, y) || !m.at(x, ys)) continue;
                ++comparedPx;
                if (std::fabs(rk[x] - r0[x]) <= 1e-3f) ++matchedPx;
            }
        }
    }
    CHECK(comparedPx > 0);                 // 비교할 픽셀이 실제로 있었는가
    CHECK(matchedPx == comparedPx);        // 전부 정수 칸 이동이었는가
    std::cout << "   비교한 픽셀 " << comparedPx << "개 중 위상 일치 " << matchedPx << "개\n";
}

// 픽셀 단위 이동(금지 설정)은 위 성질이 깨져야 한다 — 테스트가 진짜 뭔가를 재고 있다는 확인
void testPixelStepBreaksGridPhase() {
    std::cout << "2) 픽셀 단위 이동 — 위상이 깨지는 것을 검출\n";
    DisplayConfig dc = baseConfig();
    dc.blockStep = false;
    dc.speed = 41;  // block(2)의 배수가 아닌 거리로 흐르게 해서 위상이 어긋나게 한다
    MotionDisplay d("726", "591", dc, 7);
    std::vector<float> a(static_cast<size_t>(d.width())), b(static_cast<size_t>(d.width()));
    int diff = 0;
    for (int y = 1; y < d.height(); ++y) {
        d.rowAt(13, y, a.data());
        d.rowAt(0, y, b.data());
        for (int x = 0; x < d.width(); ++x)
            if (std::fabs(a[x] - b[x]) > 1e-3f) { ++diff; break; }
    }
    CHECK(diff > 0);
    CHECK(!dc.validate().empty());  // 금지 설정이므로 경고가 나와야 한다
}

// --- 3) 반짝임 배경 ---------------------------------------------------------
void testTwinkleBackground() {
    std::cout << "3) 반짝임 배경 — 시간에 따라 바뀌고, 안팎 평균이 같음\n";
    DisplayConfig dc = baseConfig();
    dc.background = Background::Twinkle;
    const Mask m = GlyphFont::makeMask("726", kDefaultGlyphScale, MotionDisplay::kMaxChars);
    MotionDisplay d("726", "591", dc, 7);

    // 한 칸 흐르는 데 걸리는 프레임 수보다 확실히 뒤인 프레임을 고른다
    const long perTick = static_cast<long>(std::ceil(dc.block * dc.hz / dc.speed));
    Split s0 = sample(d, m, 0);
    Split s1 = sample(d, m, perTick * 3);
    CHECK(!s0.outside.empty());

    int changed = 0;
    for (size_t i = 0; i < s0.outside.size(); ++i)
        if (std::fabs(s0.outside[i] - s1.outside[i]) > 1e-3f) ++changed;
    const double changedRatio = static_cast<double>(changed) / s0.outside.size();
    CHECK(changedRatio > 0.3);  // ±1 두 값이라 이론상 절반쯤 바뀐다
    std::cout << "   배경이 바뀐 비율 " << changedRatio * 100 << "%\n";

    // 사진 한 장(한 프레임)에서 안과 밖의 평균 밝기가 같아야 글자가 안 보인다
    const double gap = std::fabs(mean(s0.inside) - mean(s0.outside));
    CHECK(gap < 2.0);  // 0~255 밝기에서 2단계 미만
    std::cout << "   한 프레임 안/밖 평균 차이 " << gap << " (255 중)\n";

    // 정지 배경은 같은 조건에서 바뀌지 않아야 한다 (비교군)
    DisplayConfig st = baseConfig();
    MotionDisplay ds("726", "591", st, 7);
    Split t0 = sample(ds, m, 0), t1 = sample(ds, m, perTick * 3);
    int stChanged = 0;
    for (size_t i = 0; i < t0.outside.size(); ++i)
        if (std::fabs(t0.outside[i] - t1.outside[i]) > 1e-3f) ++stChanged;
    CHECK(stChanged == 0);
}

// --- 4) validate() ----------------------------------------------------------
void testValidate() {
    std::cout << "4) 설계 규칙 경고\n";
    DisplayConfig ok = baseConfig();
    CHECK(ok.validate().empty());           // 설계 기본값에는 경고가 없어야 한다
    CHECK(ok.dotsPerStroke() >= 5.0);       // 획 굵기 점 6개

    DisplayConfig bad = baseConfig();
    bad.soft = true;
    bad.speed = 160;
    bad.block = 1;
    CHECK(bad.validate().size() >= 3);
    CHECK(!bad.describe().empty());

    DisplayConfig decoy = baseConfig();
    decoy.mode = Protection::MotionDecoy;
    CHECK(!decoy.validate().empty());       // 미끼 on 은 경고 대상
}
}  // namespace

int main() {
    testBlockStepKeepsGridPhase();
    testPixelStepBreaksGridPhase();
    testTwinkleBackground();
    testValidate();
    std::cout << "\n통과 " << g_pass << ", 실패 " << g_fail << "\n";
    return g_fail == 0 ? 0 : 1;
}
