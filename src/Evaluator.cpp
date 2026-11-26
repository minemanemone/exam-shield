#include "Evaluator.h"

#include <cmath>
#include <stdexcept>

double Evaluator::mse(const Image& a, const Image& b) {
    if (a.empty() || b.empty()) throw std::invalid_argument("MSE: 빈 이미지는 비교할 수 없습니다");
    if (a.width() != b.width() || a.height() != b.height())
        throw std::invalid_argument("MSE: 두 이미지의 크기가 다릅니다");

    double sum = 0.0;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            for (int c = 0; c < 3; ++c) {
                double d = static_cast<double>(a.get(x, y, c)) - b.get(x, y, c);
                sum += d * d;
            }
        }
    }
    return sum / (static_cast<double>(a.width()) * a.height() * 3);
}

double Evaluator::psnr(const Image& a, const Image& b) {
    double m = mse(a, b);
    if (m <= 0.0) return 99.0;  // 완전히 같은 이미지 (수학적으로는 무한대)
    return 10.0 * std::log10(255.0 * 255.0 / m);
}

std::string Evaluator::runOcr(const std::string& imagePath, const std::string& lang) {
    // TODO(담당: ___): Tesseract 연동
    // 힌트
    //  - Tesseract를 C++ 라이브러리로 링크하는 건 설치가 까다로우니,
    //    명령어로 실행하고 결과 텍스트 파일을 읽는 방식이 쉬움
    //      tesseract 입력.png results/ocr_out -l kor+eng
    //    → results/ocr_out.txt 가 생김
    //  - std::system()으로 실행하고, 반환값이 0이 아니면 실패 처리
    //  - std::ifstream으로 txt 파일을 통째로 읽어서 반환
    //  - Windows에서 경로에 공백이 있으면 큰따옴표로 감싸야 함
    (void)imagePath;
    (void)lang;
    return "";
}

double Evaluator::charAccuracy(const std::string& truth, const std::string& ocr) {
    // TODO(담당: ___): 문자 정확도 구현
    // 힌트
    //  - 한글은 UTF-8에서 한 글자가 3바이트라서 std::string 길이로 세면 틀림
    //    → UTF-8을 std::u32string(한 글자 = 원소 하나)으로 바꾼 뒤 비교
    //  - 공백, 줄바꿈은 빼고 비교하는 게 공정함
    //  - 정확도 = 1 - editDistance(정답, OCR결과) / 정답 길이   (0 미만이면 0)
    (void)truth;
    (void)ocr;
    return 0.0;
}

int Evaluator::editDistance(const std::u32string& a, const std::u32string& b) {
    // TODO(담당: ___): 레벤슈타인 거리 (동적 계획법)
    // 힌트
    //  - dp[i][j] = a의 앞 i글자를 b의 앞 j글자로 바꾸는 최소 편집 횟수
    //  - dp[i][j] = min(삭제 dp[i-1][j] + 1,
    //                   삽입 dp[i][j-1] + 1,
    //                   교체 dp[i-1][j-1] + (a[i-1] != b[j-1]))
    //  - 보고서 "알고리즘" 항목에 쓰기 좋은 부분!
    (void)a;
    (void)b;
    return 0;
}
