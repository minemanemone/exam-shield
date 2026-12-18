#pragma once
#include <string>

#include "Image.h"

// ============================================================
//  CBT(컴퓨터 화면 시험)용 프레임 교대 방식
//
//  화면에 두 장(A, B)을 아주 빠르게 번갈아 띄운다.
//  사람 눈은 두 장을 섞어서(평균) 보므로 진짜 글이 보이고,
//  카메라는 셔터가 빠르면 한 장만 찍어서 다른 내용을 보게 된다.
//
//  핵심 조건: 모든 픽셀에서 (A + B) / 2 == 진짜 글
// ============================================================

namespace cbt {

// 배경 밝기. A, B를 만들 때 값이 0~255를 벗어나지 않도록 가운데쯤에 둔다
// (가짜 글 방식은 B = 2*진짜 - 가짜 라서 진하기의 2배만큼 위아래로 움직임)
constexpr int kBackground = 160;

// 진하기(배경과 글자의 밝기 차) 허용 범위. 70을 넘으면 값이 잘려서 평균이 깨짐
constexpr int kMinContrast = 15;
constexpr int kMaxContrast = 70;

// 흰 바탕 검은 글씨 이미지를 "배경 160, 글자 160-진하기"인 회색 이미지로 바꿈
// 크기가 다르면 width x height 로 맞춘다 (가장 가까운 픽셀을 가져옴)
Image toScreenLevels(const Image& src, int contrast, int width, int height);

// 회색 이미지 도우미 (R, G, B를 모두 같은 값으로 다룸)
int gray(const Image& img, int x, int y);
void setGray(Image& img, int x, int y, int value);  // 0~255 밖이면 잘라냄

}  // namespace cbt

// 한 번 나눈 결과물
struct FramePair {
    Image real;   // 사람 눈에 보여야 할 글. A와 B의 평균이 정확히 이것이어야 함
    Image decoy;  // 카메라에 보여 줄 가짜 글 (노이즈 방식이면 비어 있음)
    Image a;      // 번갈아 띄울 첫째 장
    Image b;      // 번갈아 띄울 둘째 장
};

// 모든 프레임 교대 방식의 공통 부모 (추상 클래스)
//
// split()이 공통 순서(진짜 글 준비 → 두 장 만들기)를 정해 두고,
// 실제로 두 장을 채우는 fill()만 자식 클래스가 구현한다 (템플릿 메서드 패턴)
class FrameSplitter {
public:
    explicit FrameSplitter(int contrast);
    virtual ~FrameSplitter() = default;

    virtual std::string name() const = 0;
    virtual std::string describe() const = 0;

    // 진짜 글 이미지(흰 바탕 검은 글씨)를 받아 A, B 두 장으로 나눔
    FramePair split(const Image& realSource) const;

    int contrast() const { return contrast_; }

protected:
    // out.real 이 준비된 상태에서 호출됨. out.a, out.b (필요하면 out.decoy)를 채울 것
    virtual void fill(FramePair& out) const = 0;

private:
    int contrast_;
};
