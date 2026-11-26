#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "Evaluator.h"
#include "FilterPipeline.h"
#include "Image.h"
#include "filters/GhostOverlayFilter.h"
#include "filters/GridPatternFilter.h"
#include "filters/IsoluminantColorFilter.h"
#include "filters/WavePatternFilter.h"

#ifdef _WIN32
// windows.h가 max/min 매크로를 정의해서 numeric_limits<>::max()를 깨뜨림
#define NOMINMAX
#include <windows.h>
#endif

// ---------- 입력 도우미 (잘못된 입력 예외 처리) ----------

static int readInt(const std::string& prompt, int minV, int maxV) {
    while (true) {
        std::cout << prompt;
        int v;
        if (std::cin >> v && v >= minV && v <= maxV) {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return v;
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  " << minV << " ~ " << maxV << " 사이의 숫자를 입력하세요.\n";
    }
}

static double readDouble(const std::string& prompt, double minV, double maxV) {
    while (true) {
        std::cout << prompt;
        double v;
        if (std::cin >> v && v >= minV && v <= maxV) {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            return v;
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "  " << minV << " ~ " << maxV << " 사이의 값을 입력하세요.\n";
    }
}

static std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string s;
    std::getline(std::cin, s);
    return s;
}

// ---------- 필터 생성 메뉴 ----------

static std::unique_ptr<Filter> createFilterFromMenu() {
    std::cout << "\n[추가할 기법]\n"
              << " 1. 물결선 배경\n"
              << " 2. 미세 격자\n"
              << " 3. 유령 글자 / 지시문 겹치기\n"
              << " 4. 등밝기 색 조합\n"
              << " 0. 취소\n";
    int choice = readInt("선택 > ", 0, 4);

    switch (choice) {
        case 1: {
            double wl = readDouble("  물결 주기(px, 10~200) > ", 10, 200);
            double amp = readDouble("  물결 높이(px, 1~50) > ", 1, 50);
            int gap = readInt("  선 간격(px, 3~100) > ", 3, 100);
            int dark = readInt("  진하기(0~255) > ", 0, 255);
            return std::make_unique<WavePatternFilter>(wl, amp, gap, static_cast<uint8_t>(dark));
        }
        case 2: {
            int sp = readInt("  격자 간격(px, 2~50) > ", 2, 50);
            int dark = readInt("  진하기(0~255) > ", 0, 255);
            return std::make_unique<GridPatternFilter>(sp, static_cast<uint8_t>(dark));
        }
        case 3: {
            std::string path = readLine("  겹칠 이미지 경로 > ");
            double op = readDouble("  불투명도(0.0~1.0) > ", 0.0, 1.0);
            return std::make_unique<GhostOverlayFilter>(path, op);  // 파일 없으면 예외
        }
        case 4: {
            int r = readInt("  글자색 R(0~255) > ", 0, 255);
            int g = readInt("  글자색 G(0~255) > ", 0, 255);
            int b = readInt("  글자색 B(0~255) > ", 0, 255);
            int th = readInt("  글자로 볼 밝기 기준(0~255, 보통 128) > ", 0, 255);
            return std::make_unique<IsoluminantColorFilter>(
                static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b),
                static_cast<uint8_t>(th));
        }
        default:
            return nullptr;
    }
}

// ---------- 자기 점검 (핵심 계산이 맞는지 시작할 때 한 번 확인) ----------

static void selfCheck() {
    Image a(4, 4, 255);
    Image b = a;

    if (Evaluator::mse(a, b) != 0.0) std::cerr << "[점검 실패] 같은 이미지의 MSE가 0이 아님\n";
    if (Evaluator::psnr(a, b) < 98.0) std::cerr << "[점검 실패] 같은 이미지의 PSNR이 너무 낮음\n";

    // 4x4, 간격 2 -> 격자선 픽셀 12개가 10만큼 어두워짐 -> MSE = 12*3*100 / 48 = 75
    GridPatternFilter(2, 10).apply(b);
    if (b.get(0, 0, 0) != 245) std::cerr << "[점검 실패] 격자선 픽셀이 어두워지지 않음\n";
    if (b.get(1, 1, 0) != 255) std::cerr << "[점검 실패] 격자선이 아닌 픽셀이 바뀜\n";
    if (Evaluator::mse(a, b) != 75.0) std::cerr << "[점검 실패] MSE 계산값이 다름\n";

    // 진하기가 원래 밝기보다 크면 0에서 멈춰야 함 (음수로 넘어가면 안 됨)
    Image c(1, 1, 10);
    GridPatternFilter(1, 255).apply(c);
    if (c.get(0, 0, 0) != 0) std::cerr << "[점검 실패] 어두워질 때 0 아래로 넘어감\n";

    // 물결선: 흰 배경에는 선이 그려지고, 이미 어두운 글자 위에는 안 그려져야 함
    Image w(40, 40, 255);
    WavePatternFilter(60, 6, 7, 50).apply(w);
    int changed = 0;
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x)
            if (w.get(x, y, 0) != 255) ++changed;
    if (changed == 0) std::cerr << "[점검 실패] 물결선이 하나도 안 그려짐\n";

    Image dark(40, 40, 0);
    WavePatternFilter(60, 6, 7, 50).apply(dark);
    if (dark.get(20, 20, 0) != 0) std::cerr << "[점검 실패] 물결선이 글자 위를 덮음\n";

    // 등밝기: 글자와 배경의 밝기가 같아야 함 (흑백으로 바꾸면 글자가 사라짐)
    Image iso(2, 1, 255);
    for (int ch = 0; ch < 3; ++ch) iso.set(0, 0, ch, 0);
    IsoluminantColorFilter(255, 90, 90, 128).apply(iso);
    if (std::fabs(iso.luminance(0, 0) - iso.luminance(1, 0)) > 1.5)
        std::cerr << "[점검 실패] 등밝기 색의 밝기가 서로 다름\n";
}

// ---------- 메인 ----------

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);  // 한글 깨짐 방지
    SetConsoleCP(CP_UTF8);
#endif

    selfCheck();

    Image original;
    std::string originalPath;
    Image result;
    FilterPipeline pipeline;

    std::cout << "==============================================\n"
              << "  AI 안경 인식 방해 시험지 생성기 (중간 버전)\n"
              << "==============================================\n";

    while (true) {
        std::cout << "\n현재 이미지: " << (original.empty() ? "(없음)" : originalPath)
                  << "  |  적용할 기법: " << pipeline.size() << "개\n"
                  << " 1. 시험지 이미지 불러오기\n"
                  << " 2. 기법 추가\n"
                  << " 3. 기법 목록 보기 / 삭제\n"
                  << " 4. 적용하고 저장하기\n"
                  << " 5. 효과 평가 (원본 vs 결과)\n"
                  << " 0. 종료\n";
        int menu = readInt("선택 > ", 0, 5);

        try {
            if (menu == 0) break;

            if (menu == 1) {
                std::string path = readLine("이미지 경로 (예: samples/exam.png) > ");
                if (original.load(path)) {
                    originalPath = path;
                    std::cout << "불러옴: " << original.width() << " x " << original.height()
                              << "\n";
                } else {
                    std::cout << "파일을 열 수 없습니다. 경로를 확인하세요.\n";
                }
            } else if (menu == 2) {
                auto f = createFilterFromMenu();
                if (f) {
                    std::cout << "추가됨: " << f->name() << " (" << f->describe() << ")\n";
                    pipeline.add(std::move(f));
                }
            } else if (menu == 3) {
                if (pipeline.size() == 0) {
                    std::cout << "추가된 기법이 없습니다.\n";
                    continue;
                }
                for (size_t i = 0; i < pipeline.size(); ++i) {
                    std::cout << " " << i + 1 << ". " << pipeline.at(i).name() << " - "
                              << pipeline.at(i).describe() << "\n";
                }
                int del = readInt("삭제할 번호 (0 = 돌아가기) > ", 0,
                                  static_cast<int>(pipeline.size()));
                if (del > 0) pipeline.remove(static_cast<size_t>(del - 1));
            } else if (menu == 4) {
                if (original.empty()) {
                    std::cout << "먼저 이미지를 불러오세요.\n";
                    continue;
                }
                result = pipeline.run(original);
                std::string out = readLine("저장할 경로 (예: results/out.png) > ");
                std::cout << (result.save(out) ? "저장 완료: " + out
                                               : std::string("저장 실패 (폴더가 있는지 확인)"))
                          << "\n";
            } else if (menu == 5) {
                if (original.empty()) {
                    std::cout << "먼저 이미지를 불러오세요.\n";
                    continue;
                }
                result = pipeline.run(original);  // 4번 이후 기법이 바뀌었을 수 있으므로 다시 계산
                std::cout << "MSE : " << Evaluator::mse(original, result) << "\n"
                          << "PSNR: " << Evaluator::psnr(original, result) << " dB\n";
                // TODO(담당: ___): OCR 인식률 비교 출력
                //  1) 원본/결과 이미지를 각각 runOcr()로 읽기
                //  2) 정답 문장 파일(samples/exam_truth.txt)과 charAccuracy()로 비교
                //  3) "인식률 95% → 40%" 형태로 출력
            }
        } catch (const std::exception& e) {
            std::cout << "오류: " << e.what() << "\n";
        }
    }

    std::cout << "종료합니다.\n";
    return 0;
}
