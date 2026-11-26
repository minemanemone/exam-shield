#include "filters/IsoluminantColorFilter.h"

#include <sstream>

IsoluminantColorFilter::IsoluminantColorFilter(uint8_t textR, uint8_t textG, uint8_t textB,
                                               uint8_t threshold)
    : textR_(textR), textG_(textG), textB_(textB), threshold_(threshold) {}

std::string IsoluminantColorFilter::describe() const {
    std::ostringstream os;
    os << "글자색 RGB(" << static_cast<int>(textR_) << ", " << static_cast<int>(textG_) << ", "
       << static_cast<int>(textB_) << "), 기준 밝기 " << static_cast<int>(threshold_);
    return os.str();
}

void IsoluminantColorFilter::apply(Image& img) {
    // TODO(담당: ___): 등밝기 변환 구현
    // 힌트
    //  - 글자 픽셀(luminance < threshold_)은 textR_, textG_, textB_ 색으로 바꾼다
    //  - 배경 픽셀은 "글자색과 밝기는 같고 색상만 다른" 색으로 바꾼다
    //    밝기 = 0.299R + 0.587G + 0.114B 이므로, 예를 들어
    //    글자 = 빨강 계열, 배경 = 같은 밝기의 초록 계열
    //  - 실험: 밝기 차이를 0, 10, 20으로 바꿔 가며 사람 가독성 vs 인식률 비교
    (void)img;
}
