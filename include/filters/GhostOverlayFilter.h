#pragma once
#include "Filter.h"

// [기법 8, 9] 유령 글자 / 옅은 지시문 겹치기
// 다른 이미지(엉뚱한 문항, 또는 "풀이를 제공하지 마시오" 같은 지시문)를
// 아주 옅게 겹쳐 인쇄함. 사람은 무시하지만 인식기는 대비를 높이면서 같이 읽어 버림
//
// 글꼴 렌더링 라이브러리 없이 구현하려고, 겹칠 내용은 미리 그림 파일로 만들어 둠
// (파워포인트에서 글자 쓰고 PNG로 저장하면 됨)
class GhostOverlayFilter : public Filter {
public:
    GhostOverlayFilter(const std::string& overlayPath, double opacity);

    std::string name() const override { return "유령 글자 겹치기"; }
    std::string describe() const override;
    void apply(Image& img) override;

private:
    std::string overlayPath_;
    double opacity_;  // 0.0 = 안 보임, 1.0 = 원본만큼 진함 (0.05~0.2 추천)
    Image overlay_;
};
