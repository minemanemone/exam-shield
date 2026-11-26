#pragma once
#include "Filter.h"

// [기법 2] 지폐식 물결선 배경
// 글자 획과 비슷한 굵기의 옅은 곡선을 배경에 깔아서
// 문자 인식기가 글자와 배경을 분리하는 단계를 방해함
class WavePatternFilter : public Filter {
public:
    WavePatternFilter(double wavelength, double amplitude, int lineSpacing, uint8_t darkness);

    std::string name() const override { return "물결선 배경"; }
    std::string describe() const override;
    void apply(Image& img) override;

private:
    double wavelength_;  // 물결 한 주기의 가로 길이(px)
    double amplitude_;   // 물결의 위아래 높이(px)
    int lineSpacing_;    // 물결선 사이 간격(px)
    uint8_t darkness_;   // 선을 얼마나 진하게 할지 (0 = 안 보임, 255 = 검정)
};
