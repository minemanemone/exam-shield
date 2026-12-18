#pragma once
#include "cbt/FrameSplitter.h"

// 프레임 교대 결과를 숫자로 재는 보고서
//
// "보인다"의 정의: 그 글의 획 픽셀이 배경 픽셀보다 평균적으로 얼마나 어두운가.
// 진하기로 나눠서 비율로 나타냄 (1.0 = 원래 진하기만큼 또렷, 0 = 안 보임).
//
// 두 글의 획이 같은 자리에 겹치면 어느 글이 보이는지 구분이 안 되므로,
// 한쪽 글에만 획이 있는 픽셀만 골라서 잰다.
struct LeakReport {
    double maxAverageError = 0;  // (A+B)/2 와 진짜 글의 최대 차이. 0이어야 정상
    double realInHuman = 0;      // 사람 눈(두 장 평균)에 보이는 진짜 글  → 높아야 함
    double realInA = 0;          // A장만 찍은 카메라에 보이는 진짜 글     → 낮아야 함
    double realInB = 0;          // B장만 찍은 카메라에 보이는 진짜 글     → 낮아야 함
    double decoyInA = 0;         // A장에 보이는 가짜 글 (가짜 글 방식일 때만)
    double decoyInB = 0;         // B장에 보이는 가짜 글
    bool hasDecoy = false;
};

class CbtEvaluator {
public:
    static LeakReport measure(const FramePair& frames, int contrast);

    // 두 장의 평균 = 사람 눈에 보이는 화면 (보고서 캡처용)
    static Image average(const Image& a, const Image& b);

    // 오른쪽 위에 진단용 네모 두 개를 찍음. 측정이 끝난 뒤에 호출할 것
    //   왼쪽 네모: A, B 모두 회색 (기준)
    //   오른쪽 네모: A는 검정, B는 흰색
    // 사진 속 오른쪽 네모가 검정/흰색이면 카메라가 한 장만 잡은 것,
    // 왼쪽과 같은 회색이면 두 장이 겹쳐 찍힌 것(셔터가 느림)
    // 이미지가 너무 작아서 못 찍으면 false
    static bool stampMarkers(FramePair& frames);
};
