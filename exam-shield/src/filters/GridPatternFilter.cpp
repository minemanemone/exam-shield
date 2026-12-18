#include "filters/GridPatternFilter.h"

#include <sstream>

GridPatternFilter::GridPatternFilter(int spacing, uint8_t darkness)
    : spacing_(spacing < 1 ? 1 : spacing), darkness_(darkness) {}

std::string GridPatternFilter::describe() const {
    std::ostringstream os;
    os << "간격 " << spacing_ << "px, 진하기 " << static_cast<int>(darkness_);
    return os.str();
}

void GridPatternFilter::apply(Image& img) {
    for (int y = 0; y < img.height(); ++y) {
        for (int x = 0; x < img.width(); ++x) {
            // 가로선 또는 세로선 위에 있는 픽셀만 격자선
            if (x % spacing_ != 0 && y % spacing_ != 0) continue;
            for (int c = 0; c < 3; ++c) {
                int v = static_cast<int>(img.get(x, y, c)) - static_cast<int>(darkness_);
                img.set(x, y, c, static_cast<uint8_t>(v < 0 ? 0 : v));
            }
        }
    }
}
