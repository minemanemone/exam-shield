#pragma once
#include <cstdint>

#include "cbt/FrameSplitter.h"

// [CBT 방식 2] 랜덤 노이즈 교대 (비교용)
//   A = 진짜 글 + 노이즈
//   B = 진짜 글 - 노이즈           →  (A + B) / 2 = 진짜 글
//
// 노이즈는 평균이 0이라 넓은 면적에서 상쇄되고, 카메라 한 장에도 진짜 글이 그대로 남는다.
// "왜 가짜 글 방식이 필요한가"를 숫자로 보여 주려고 남겨 둔 방식
class NoiseSplitter : public FrameSplitter {
public:
    NoiseSplitter(int contrast, int blockSize, uint32_t seed = 1);

    std::string name() const override { return "랜덤 노이즈 교대"; }
    std::string describe() const override;

protected:
    void fill(FramePair& out) const override;

private:
    int blockSize_;  // 노이즈 알갱이 크기(px)
    uint32_t seed_;
};
