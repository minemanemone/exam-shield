#include "cbt/FrameSplitter.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cbt {

int gray(const Image& img, int x, int y) { return img.get(x, y, 0); }

void setGray(Image& img, int x, int y, int value) {
    // int로 계산한 뒤 잘라야 uint8_t 래핑(-10 → 246)이 안 생김
    const auto v = static_cast<uint8_t>(std::clamp(value, 0, 255));
    for (int c = 0; c < 3; ++c) img.set(x, y, c, v);
}

Image toScreenLevels(const Image& src, int contrast, int width, int height) {
    if (src.empty()) throw std::invalid_argument("빈 이미지는 변환할 수 없습니다");
    Image out(width, height, static_cast<uint8_t>(kBackground));

    for (int y = 0; y < height; ++y) {
        // 크기가 다르면 비율에 맞는 원본 픽셀을 가져옴 (가장 가까운 픽셀)
        const int sy = static_cast<int>(static_cast<long long>(y) * src.height() / height);
        for (int x = 0; x < width; ++x) {
            const int sx = static_cast<int>(static_cast<long long>(x) * src.width() / width);
            // 잉크 양: 흰색 0.0 ~ 검정 1.0. 글자 가장자리의 중간 밝기(안티에일리어싱)도 살림
            const double ink = (255.0 - src.luminance(sx, sy)) / 255.0;
            setGray(out, x, y, static_cast<int>(std::lround(kBackground - contrast * ink)));
        }
    }
    return out;
}

}  // namespace cbt

FrameSplitter::FrameSplitter(int contrast) : contrast_(contrast) {
    if (contrast < cbt::kMinContrast || contrast > cbt::kMaxContrast)
        throw std::invalid_argument("진하기는 15 ~ 70 사이여야 합니다");
}

FramePair FrameSplitter::split(const Image& realSource) const {
    FramePair out;
    out.real = cbt::toScreenLevels(realSource, contrast_, realSource.width(), realSource.height());
    out.a = Image(out.real.width(), out.real.height());
    out.b = Image(out.real.width(), out.real.height());
    fill(out);  // 가상 함수 → 실제 방식(가짜 글 / 노이즈)에 맞게 두 장을 채움
    return out;
}
