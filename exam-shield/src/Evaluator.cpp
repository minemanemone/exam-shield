#include "Evaluator.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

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

// ---------- OCR ----------

// 실행할 Tesseract 명령 이름
static std::string tesseractCommand() {
#ifdef _WIN32
    // Windows 설치 프로그램은 PATH를 등록하지 않는 경우가 많아 기본 설치 위치를 먼저 확인
    const std::string installed = "C:\\Program Files\\Tesseract-OCR\\tesseract.exe";
    if (std::ifstream(installed).good()) return "\"" + installed + "\"";
#endif
    return "tesseract";
}

std::string Evaluator::runOcr(const std::string& imagePath, const std::string& lang) {
    // 경로에 따옴표가 있으면 명령어가 깨지므로 거절
    if (imagePath.find('"') != std::string::npos) return "";

    const std::string outBase = imagePath + ".ocr";  // Tesseract가 뒤에 .txt를 붙임
    const std::string outPath = outBase + ".txt";
    std::remove(outPath.c_str());  // 이전 실행 결과를 읽는 일이 없도록 먼저 삭제

    // 경로에 공백이 있어도 되도록 따옴표로 감쌈
    std::string cmd = tesseractCommand() + " \"" + imagePath + "\" \"" + outBase + "\" -l " + lang;
#ifdef _WIN32
    // cmd.exe는 명령이 따옴표로 시작하면 맨 바깥 따옴표 한 쌍을 벗겨내므로 한 겹 더 씌움
    cmd = "\"" + cmd + "\"";
#endif
    if (std::system(cmd.c_str()) != 0) return "";

    std::string text;
    {
        std::ifstream in(outPath, std::ios::binary);
        if (!in) return "";
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }  // 파일을 닫은 뒤에 삭제
    std::remove(outPath.c_str());
    return text;
}

// ---------- 문자 정확도 ----------

// UTF-8 → u32string (한 글자 = 원소 하나). 비교에서 뺄 공백 문자와 BOM은 버림
// 잘못된 바이트는 U+FFFD 한 글자로 취급
static std::u32string decodeWithoutSpaces(const std::string& s) {
    std::u32string out;
    size_t i = 0;
    while (i < s.size()) {
        const unsigned char lead = static_cast<unsigned char>(s[i]);
        char32_t cp = 0xFFFD;
        int extra = 0;  // 첫 바이트 뒤에 따라오는 바이트 수

        if (lead < 0x80) {
            cp = lead;
        } else if ((lead & 0xE0) == 0xC0) {
            cp = lead & 0x1F;
            extra = 1;
        } else if ((lead & 0xF0) == 0xE0) {
            cp = lead & 0x0F;
            extra = 2;
        } else if ((lead & 0xF8) == 0xF0) {
            cp = lead & 0x07;
            extra = 3;
        }
        ++i;

        for (; extra > 0; --extra, ++i) {
            if (i >= s.size() || (static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) {
                cp = 0xFFFD;  // 중간에 끊긴 글자
                break;
            }
            cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
        }

        const bool skip = cp == U' ' || (cp >= U'\t' && cp <= U'\r')  // 탭, 줄바꿈, \f
                          || cp == 0x00A0 || cp == 0x3000             // 특수 공백
                          || cp == 0xFEFF;                            // BOM
        if (!skip) out.push_back(cp);
    }
    return out;
}

double Evaluator::charAccuracy(const std::string& truth, const std::string& ocr) {
    const std::u32string t = decodeWithoutSpaces(truth);
    const std::u32string o = decodeWithoutSpaces(ocr);
    if (t.empty()) return o.empty() ? 1.0 : 0.0;  // 0으로 나누기 방지

    const double acc = 1.0 - static_cast<double>(editDistance(t, o)) / t.size();
    return std::max(0.0, acc);  // OCR이 엉뚱한 글자를 많이 읽으면 음수가 될 수 있음
}

int Evaluator::editDistance(const std::u32string& a, const std::u32string& b) {
    // 레벤슈타인 거리 (동적 계획법)
    // dp[i][j] = a의 앞 i글자를 b의 앞 j글자로 바꾸는 최소 편집 횟수
    // 윗줄(i-1)만 있으면 다음 줄을 구할 수 있어서 두 줄만 보관
    // 시간 O(|a| x |b|), 메모리 O(|b|)
    std::vector<int> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = static_cast<int>(j);  // 삽입 j번

    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = static_cast<int>(i);  // 삭제 i번
        for (size_t j = 1; j <= b.size(); ++j) {
            const int replace = prev[j - 1] + (a[i - 1] != b[j - 1] ? 1 : 0);
            cur[j] = std::min({prev[j] + 1,     // 삭제
                               cur[j - 1] + 1,  // 삽입
                               replace});       // 교체 (같은 글자면 비용 0)
        }
        prev.swap(cur);
    }
    return prev[b.size()];
}
