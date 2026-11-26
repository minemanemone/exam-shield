#include "filters/WavePatternFilter.h"

#include <sstream>

WavePatternFilter::WavePatternFilter(double wavelength, double amplitude, int lineSpacing,
                                     uint8_t darkness)
    : wavelength_(wavelength), amplitude_(amplitude), lineSpacing_(lineSpacing),
      darkness_(darkness) {}

std::string WavePatternFilter::describe() const {
    std::ostringstream os;
    os << "주기 " << wavelength_ << "px, 높이 " << amplitude_ << "px, 간격 " << lineSpacing_
       << "px, 진하기 " << static_cast<int>(darkness_);
    return os.str();
}

void WavePatternFilter::apply(Image& img) {
    // TODO(담당: ___): 물결선 그리기 구현
    // 힌트
    //  - 각 픽셀 (x, y)에 대해 "가장 가까운 물결선까지의 세로 거리"를 구한다.
    //    물결선 k번째의 y좌표 = k * lineSpacing_ + amplitude_ * sin(2π * x / wavelength_)
    //  - 그 거리가 1px 이하이면 선 위에 있는 픽셀 → 원래 색을 darkness_만큼 어둡게
    //  - 글자(이미 어두운 픽셀)는 건드리지 않는 게 사람 눈에 덜 거슬린다
    (void)img;
}
