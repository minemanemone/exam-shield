#pragma once
#include "Filter.h"

// [기법 1] 미세 격자 무늬
// 아주 촘촘한 옅은 격자를 깔아서, 카메라로 찍을 때 모아레(물결무늬)를 유도함
class GridPatternFilter : public Filter {
public:
    GridPatternFilter(int spacing, uint8_t darkness);

    std::string name() const override { return "미세 격자"; }
    std::string describe() const override;
    void apply(Image& img) override;

private:
    int spacing_;       // 격자 간격(px). 작을수록 촘촘함 (2~4 추천)
    uint8_t darkness_;  // 선 진하기
};
