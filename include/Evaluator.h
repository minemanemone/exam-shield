#pragma once
#include <string>

#include "Image.h"

// 효과 측정 담당
//  1) 인식 방해 정도: OCR 결과가 정답 글자와 얼마나 달라졌나 (문자 정확도)
//  2) 가독성 손실: 원본 이미지와 처리본이 픽셀 단위로 얼마나 달라졌나 (MSE, PSNR)
class Evaluator {
public:
    // 두 이미지의 평균 제곱 오차. 0이면 완전히 같음
    static double mse(const Image& a, const Image& b);

    // 최대 신호 대 잡음비(dB). 높을수록 원본과 비슷함 (보통 30dB 이상이면 차이가 잘 안 보임)
    static double psnr(const Image& a, const Image& b);

    // 외부 Tesseract 프로그램을 실행해서 이미지 속 글자를 읽어 옴
    // 실패하면 빈 문자열 반환
    static std::string runOcr(const std::string& imagePath, const std::string& lang = "kor+eng");

    // 정답 문장과 OCR 결과를 비교한 문자 정확도(0.0 ~ 1.0)
    static double charAccuracy(const std::string& truth, const std::string& ocr);

private:
    // 편집 거리(레벤슈타인 거리): 한 문자열을 다른 문자열로 바꾸는 최소 편집 횟수
    static int editDistance(const std::u32string& a, const std::u32string& b);
};
