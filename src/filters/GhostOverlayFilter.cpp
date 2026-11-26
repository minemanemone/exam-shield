#include "filters/GhostOverlayFilter.h"

#include <sstream>
#include <stdexcept>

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
    // TODO(담당: ___): 알파 블렌딩 구현
    // 힌트
    //  - 겹칠 이미지에서 "어두운 픽셀(글자 부분)"만 골라서 섞는다 (흰 배경은 무시)
    //  - 결과 = 원본 * (1 - opacity_) + 겹칠색 * opacity_
    //  - 이미 원본 글자가 있는 픽셀은 원본을 유지하면 사람 눈에 더 잘 읽힘
    //  - overlay_ 크기가 다르면: 바둑판처럼 반복(x % w, y % h)하거나 늘려서 맞추기
    (void)img;
}
