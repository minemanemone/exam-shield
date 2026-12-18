#include "filters/WavePatternFilter.h"

#include <cmath>
#include <sstream>

// 이 밝기보다 어두우면 원래 글자로 보고 건드리지 않음 (사람 가독성 유지)
static const double kTextLuminance = 128.0;

WavePatternFilter::WavePatternFilter(double wavelength, double amplitude, int lineSpacing,
                                     uint8_t darkness)
    : wavelength_(wavelength > 0.0 ? wavelength : 1.0), amplitude_(amplitude),
      lineSpacing_(lineSpacing > 0 ? lineSpacing : 1), darkness_(darkness) {}

std::string WavePatternFilter::describe() const {
    std::ostringstream os;
    os << "주기 " << wavelength_ << "px, 높이 " << amplitude_ << "px, 간격 " << lineSpacing_
       << "px, 진하기 " << static_cast<int>(darkness_);
    return os.str();
}

void WavePatternFilter::apply(Image& img) {
    const double kTwoPi = 6.283185307179586;

    for (int x = 0; x < img.width(); ++x) {
        // 이 x에서 물결선 전체가 위아래로 얼마나 밀려 있는지
        double offset = amplitude_ * std::sin(kTwoPi * x / wavelength_);

        for (int y = 0; y < img.height(); ++y) {
            // 가장 가까운 물결선까지의 세로 거리
            double shifted = y - offset;
            double nearest = std::round(shifted / lineSpacing_) * lineSpacing_;
            if (std::fabs(shifted - nearest) > 1.0) continue;

            if (img.luminance(x, y) < kTextLuminance) continue;  // 글자 위에는 안 그림

            for (int c = 0; c < 3; ++c) {
                int v = static_cast<int>(img.get(x, y, c)) - static_cast<int>(darkness_);
                img.set(x, y, c, static_cast<uint8_t>(v < 0 ? 0 : v));
            }
        }
    }
}
