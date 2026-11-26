#include "filters/GhostOverlayFilter.h"

#include <sstream>
#include <stdexcept>

// 겹칠 이미지에서 이 밝기보다 밝으면 흰 배경으로 보고 건너뜀
static const double kOverlayBackground = 200.0;
// 원본에서 이 밝기보다 어두우면 원래 글자로 보고 건드리지 않음 (사람 가독성 유지)
static const double kTextLuminance = 128.0;

GhostOverlayFilter::GhostOverlayFilter(const std::string& overlayPath, double opacity)
    : overlayPath_(overlayPath), opacity_(opacity) {
    if (!overlay_.load(overlayPath_)) {
        throw std::runtime_error("겹칠 이미지를 열 수 없습니다: " + overlayPath_);
    }
}

std::string GhostOverlayFilter::describe() const {
    std::ostringstream os;
    os << overlayPath_ << ", 불투명도 " << opacity_;
    return os.str();
}

void GhostOverlayFilter::apply(Image& img) {
    if (overlay_.empty()) return;

    for (int y = 0; y < img.height(); ++y) {
        for (int x = 0; x < img.width(); ++x) {
            // 겹칠 이미지가 작으면 바둑판처럼 반복해서 채움
            int ox = x % overlay_.width();
            int oy = y % overlay_.height();

            if (overlay_.luminance(ox, oy) > kOverlayBackground) continue;  // 흰 배경은 무시
            if (img.luminance(x, y) < kTextLuminance) continue;  // 원본 글자 위에는 안 올림

            for (int c = 0; c < 3; ++c) {
                double mixed = img.get(x, y, c) * (1.0 - opacity_) + overlay_.get(ox, oy, c) * opacity_;
                img.set(x, y, c, static_cast<uint8_t>(mixed + 0.5));
            }
        }
    }
}
