#include "filters/IsoluminantColorFilter.h"

#include <sstream>

namespace {

double luminanceOf(double r, double g, double b) { return 0.299 * r + 0.587 * g + 0.114 * b; }

uint8_t clamp255(double v) {
    if (v < 0.0) return 0;
    if (v > 255.0) return 255;
    return static_cast<uint8_t>(v + 0.5);
}

// 글자색과 밝기는 같고 색상만 다른 배경색을 구한다.
// 보색(색상이 가장 멀다)을 고른 뒤, 밝기가 글자색과 같아지도록 전체를 같은 비율로 키우거나 줄임
// (밝기는 RGB에 비례하므로 k배 하면 밝기도 k배가 됨)
// shortcut: 비율이 커서 255를 넘으면 잘라내므로 밝기가 조금 어긋남.
//           색 쌍을 고정하지 않고 사용자가 아무 색이나 넣을 수 있게 하려면 HSL 변환으로 바꿀 것
void sameLuminanceColor(uint8_t r, uint8_t g, uint8_t b, uint8_t& outR, uint8_t& outG,
                        uint8_t& outB) {
    double target = luminanceOf(r, g, b);
    double cr = 255.0 - r, cg = 255.0 - g, cb = 255.0 - b;
    double lum = luminanceOf(cr, cg, cb);
    if (lum < 1.0) {  // 보색이 검정에 가까우면 비율을 못 구하므로 회색으로 대체
        cr = cg = cb = 1.0;
        lum = luminanceOf(cr, cg, cb);
    }
    double k = target / lum;
    outR = clamp255(cr * k);
    outG = clamp255(cg * k);
    outB = clamp255(cb * k);
}

}  // namespace

IsoluminantColorFilter::IsoluminantColorFilter(uint8_t textR, uint8_t textG, uint8_t textB,
                                               uint8_t threshold)
    : textR_(textR), textG_(textG), textB_(textB), threshold_(threshold) {}

std::string IsoluminantColorFilter::describe() const {
    uint8_t br, bg, bb;
    sameLuminanceColor(textR_, textG_, textB_, br, bg, bb);
    std::ostringstream os;
    os << "글자색 RGB(" << static_cast<int>(textR_) << ", " << static_cast<int>(textG_) << ", "
       << static_cast<int>(textB_) << ") / 배경색 RGB(" << static_cast<int>(br) << ", "
       << static_cast<int>(bg) << ", " << static_cast<int>(bb) << "), 기준 밝기 "
       << static_cast<int>(threshold_);
    return os.str();
}

void IsoluminantColorFilter::apply(Image& img) {
    uint8_t bgR, bgG, bgB;
    sameLuminanceColor(textR_, textG_, textB_, bgR, bgG, bgB);

    for (int y = 0; y < img.height(); ++y) {
        for (int x = 0; x < img.width(); ++x) {
            bool isText = img.luminance(x, y) < threshold_;
            img.set(x, y, 0, isText ? textR_ : bgR);
            img.set(x, y, 1, isText ? textG_ : bgG);
            img.set(x, y, 2, isText ? textB_ : bgB);
        }
    }
}
