#pragma once
#include <cstdint>
#include <string>

#include "cbt/FrameSplitter.h"

// [CBT 방식 1] 가짜 글 교대
//   A = 가짜 글
//   B = 2 * 진짜 글 - 가짜 글      →  (A + B) / 2 = 진짜 글
//
// 카메라가 A를 찍으면 가짜 문제를 읽음.
// 타일 섞기를 켜면 작은 칸마다 A와 B의 역할을 무작위로 바꿔서,
// 진짜 글이 한 장에 통째로 모이지 않고 두 장에 조각조각 흩어지게 함
class DecoySplitter : public FrameSplitter {
public:
    // 가짜 글 이미지를 파일에서 읽음 (실패하면 runtime_error)
    DecoySplitter(int contrast, const std::string& decoyPath, bool tiles, int tileSize = 28,
                  uint32_t seed = 1);
    // 이미 불러온 이미지를 그대로 사용 (자기 점검용)
    DecoySplitter(int contrast, const Image& decoySource, bool tiles, int tileSize = 28,
                  uint32_t seed = 1);

    std::string name() const override { return "가짜 글 교대"; }
    std::string describe() const override;

protected:
    void fill(FramePair& out) const override;

private:
    std::string decoyPath_;
    Image decoySource_;
    bool tiles_;
    int tileSize_;   // 타일 한 칸의 크기(px)
    uint32_t seed_;  // 같은 값이면 매번 같은 타일 배치 → 실험 재현 가능
};
