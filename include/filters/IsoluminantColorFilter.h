#pragma once
#include "Filter.h"

// [기법 7] 밝기가 같은 색 조합
// 글자와 배경을 "색은 다르지만 밝기는 같게" 바꿈
// 사람은 색 차이로 읽을 수 있지만, 흑백 변환하는 인식기에서는 글자가 사라짐
class IsoluminantColorFilter : public Filter {
public:
    IsoluminantColorFilter(uint8_t textR, uint8_t textG, uint8_t textB, uint8_t threshold);

    std::string name() const override { return "등밝기 색 조합"; }
    std::string describe() const override;
    void apply(Image& img) override;

private:
    uint8_t textR_, textG_, textB_;  // 글자에 입힐 색
    uint8_t threshold_;              // 이 밝기보다 어두우면 글자로 판단
};
