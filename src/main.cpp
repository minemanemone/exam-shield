#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "Evaluator.h"
#include "FilterPipeline.h"
#include "Image.h"
#include "cbt/CbtEvaluator.h"
#include "cbt/DecoySplitter.h"
#include "cbt/NoiseSplitter.h"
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

// ---------- OCR 인식률 비교 ----------

// 정답 문장 파일을 통째로 읽음. 없거나 비어 있으면 빈 문자열을 돌려주고 안내를 출력
static std::string readTruthFile() {
    std::string truthPath = readLine("정답 파일 경로 (엔터 = samples/exam_truth.txt) > ");
    if (truthPath.empty()) truthPath = "samples/exam_truth.txt";

    std::ifstream in(truthPath, std::ios::binary);
    std::string truth{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (truth.empty())
        std::cout << "정답 파일이 없거나 비어 있습니다 (" << truthPath << ")\n";
    return truth;
}

static void printOcrComparison(const Image& original, const Image& result) {
    const std::string truth = readTruthFile();
    if (truth.empty()) {
        std::cout << "OCR 평가 생략.\n";
        return;
    }

    // 두 이미지를 같은 방식(PNG)으로 저장해서 읽혀야 공정한 비교가 됨
    // 파일 이름을 고정해 두면 원래 경로에 한글이나 공백이 있어도 영향이 없음
    std::filesystem::create_directories("results");
    const std::string originalPng = "results/ocr_original.png";
    const std::string resultPng = "results/ocr_result.png";
    if (!original.save(originalPng) || !result.save(resultPng)) {
        std::cout << "OCR 평가 생략: results 폴더에 저장할 수 없습니다.\n";
        return;
    }

    const std::string before = Evaluator::runOcr(originalPng);
    if (before.empty()) {
        std::cout << "OCR 평가 실패: 원본에서 글자를 읽지 못했습니다.\n"
                  << "  Tesseract 설치와 한국어(kor) 언어 데이터를 확인하세요.\n";
        return;
    }
    // 원본을 읽었다면 Tesseract는 정상이므로, 결과가 비면 "아무것도 못 읽음"(0%)
    const std::string after = Evaluator::runOcr(resultPng);

    std::cout << "인식률: " << Evaluator::charAccuracy(truth, before) * 100.0 << "% → "
              << Evaluator::charAccuracy(truth, after) * 100.0 << "%\n"
              << "\n[원본에서 읽은 글자]\n" << before
              << "\n[결과에서 읽은 글자]\n" << (after.empty() ? "(없음)\n" : after);
}

// ---------- 찍은 사진의 인식률 측정 (실물 인쇄 실험용) ----------

static void measurePhotoAccuracy() {
    const std::string photoPath = readLine("사진 파일 경로 (예: results/photo_A.jpg) > ");
    if (photoPath.empty()) {
        std::cout << "경로를 입력하세요.\n";
        return;
    }
    // 파일 유무를 먼저 확인해야 "경로 오타"와 "Tesseract 문제"를 구분할 수 있음
    if (!std::ifstream(photoPath, std::ios::binary).good()) {
        std::cout << "사진 파일을 열 수 없습니다: " << photoPath << "\n";
        return;
    }

    const std::string truth = readTruthFile();
    if (truth.empty()) return;

    const std::string ocr = Evaluator::runOcr(photoPath);
    if (ocr.empty()) {
        std::cout << "인식률: 0% (글자를 하나도 못 읽음)\n"
                  << "  Tesseract가 설치돼 있는지도 함께 확인하세요. 설치 전이면 이 결과는 무의미합니다.\n";
        return;
    }

    std::cout << "인식률: " << Evaluator::charAccuracy(truth, ocr) * 100.0 << "%\n"
              << "\n[사진에서 읽은 글자]\n" << ocr;
}

// ---------- CBT 화면용 프레임 교대 ----------

// 비율(1.0 = 100%)을 "87%" 형태로. 잴 수 없는 값(NaN)은 "-"
static std::string pct(double v) {
    if (std::isnan(v)) return "  -";
    char buf[16];
    std::snprintf(buf, sizeof buf, "%3.0f%%", v * 100.0);
    return buf;
}

static void printLeakReport(const LeakReport& r) {
    std::cout << "  사람 눈(두 장 평균)에 보이는 진짜 글 : " << pct(r.realInHuman)
              << "   (높을수록 좋음)\n"
              << "  카메라 A장에 새어 나간 진짜 글       : " << pct(r.realInA)
              << "   (낮을수록 좋음)\n"
              << "  카메라 B장에 새어 나간 진짜 글       : " << pct(r.realInB)
              << "   (낮을수록 좋음)\n";
    if (r.hasDecoy)
        std::cout << "  카메라에 보이는 가짜 글 (A / B)      : " << pct(r.decoyInA) << " / "
                  << pct(r.decoyInB) << "\n";
    std::cout << "  평균 오차 (0이어야 정상)             : " << r.maxAverageError << "\n";
}

static std::unique_ptr<FrameSplitter> createSplitterFromMenu() {
    std::cout << "\n[프레임 교대 방식]\n"
              << " 1. 가짜 글 교대 (카메라에 가짜 문제를 보여 줌)\n"
              << " 2. 랜덤 노이즈 교대 (비교용)\n"
              << " 0. 취소\n";
    int choice = readInt("선택 > ", 0, 2);
    if (choice == 0) return nullptr;

    int con = readInt("  진하기(15~70, 낮을수록 카메라가 어려워지지만 눈도 흐려짐) > ",
                      cbt::kMinContrast, cbt::kMaxContrast);
    if (choice == 1) {
        std::string path = readLine("  가짜 글 이미지 경로 (엔터 = samples/cbt_decoy.png) > ");
        if (path.empty()) path = "samples/cbt_decoy.png";
        bool tiles = readInt("  타일 섞기 (1 = 켬, 0 = 끔) > ", 0, 1) == 1;
        return std::make_unique<DecoySplitter>(con, path, tiles);  // 파일 없으면 예외
    }
    int blk = readInt("  노이즈 알갱이 크기(px, 1~24) > ", 1, 24);
    return std::make_unique<NoiseSplitter>(con, blk);
}

// 7번: 프레임 두 장을 만들어 저장하고 새는 정도를 출력
static void makeCbtFrames(const Image& realSource) {
    auto splitter = createSplitterFromMenu();
    if (!splitter) return;

    FramePair frames = splitter->split(realSource);
    std::cout << "\n[" << splitter->name() << "] " << splitter->describe() << "\n";
    printLeakReport(CbtEvaluator::measure(frames, splitter->contrast()));

    // 진단 네모는 측정이 끝난 뒤에 찍어야 측정값에 섞이지 않음
    if (!CbtEvaluator::stampMarkers(frames))
        std::cout << "  (이미지가 작아서 진단용 네모는 생략)\n";

    std::filesystem::create_directories("results");
    const bool ok = frames.a.save("results/cbt_A.png") && frames.b.save("results/cbt_B.png") &&
                    CbtEvaluator::average(frames.a, frames.b).save("results/cbt_human.png");
    if (!ok) {
        std::cout << "저장 실패: results 폴더를 확인하세요.\n";
        return;
    }
    std::cout << "\n저장 완료\n"
              << "  results/cbt_A.png      카메라가 A장을 찍었을 때\n"
              << "  results/cbt_B.png      카메라가 B장을 찍었을 때\n"
              << "  results/cbt_human.png  사람 눈에 보이는 화면 (두 장 평균)\n"
              << "화면에 띄우려면 cbt/player.html 을 브라우저(Chrome)로 여세요.\n";
}

// 8번: 진하기 / 타일 / 방식별 비교표 (보고서용)
static void printCbtComparison(const Image& realSource) {
    std::string path = readLine("가짜 글 이미지 경로 (엔터 = samples/cbt_decoy.png) > ");
    if (path.empty()) path = "samples/cbt_decoy.png";
    Image decoy;
    if (!decoy.load(path)) {
        std::cout << "가짜 글 이미지를 열 수 없습니다: " << path << "\n";
        return;
    }

    std::cout << "\n[1] 가짜 글 교대 — 사람 눈은 높아야 하고, 카메라 A/B는 낮아야 함\n"
              << "진하기 | 타일 | 사람 눈 | 카메라 A / B (진짜 글) | 카메라 A / B (가짜 글)\n"
              << std::string(76, '-') << "\n";
    for (int con : {50, 30, 20}) {
        for (bool tiles : {false, true}) {
            DecoySplitter s(con, decoy, tiles);
            LeakReport r = CbtEvaluator::measure(s.split(realSource), con);
            std::cout << "  " << con << "   |  " << (tiles ? "켬" : "끔") << "  |  "
                      << pct(r.realInHuman) << "   |     " << pct(r.realInA) << " / "
                      << pct(r.realInB) << "        |     " << pct(r.decoyInA) << " / "
                      << pct(r.decoyInB) << "\n";
        }
    }

    std::cout << "\n[2] 랜덤 노이즈 교대 (진하기 50) — 알갱이 크기별\n"
              << "알갱이 | 사람 눈 | 카메라 A / B (진짜 글)\n"
              << std::string(42, '-') << "\n";
    for (int blk : {1, 2, 4, 8, 16, 24}) {
        NoiseSplitter s(50, blk);
        LeakReport r = CbtEvaluator::measure(s.split(realSource), 50);
        std::cout << "  " << (blk < 10 ? " " : "") << blk << "px |  " << pct(r.realInHuman)
                  << "   |  " << pct(r.realInA) << " / " << pct(r.realInB) << "\n";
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

    // 문자 정확도: kitten → sitting 은 편집 3번, 정답 6글자 → 0.5
    if (std::fabs(Evaluator::charAccuracy("kitten", "sitting") - 0.5) > 1e-9)
        std::cerr << "[점검 실패] 편집 거리 계산이 다름\n";
    // 한글은 바이트가 아니라 글자 단위로 세야 함 (3글자 중 1글자 틀림)
    if (std::fabs(Evaluator::charAccuracy("가나다", "가나라") - 2.0 / 3.0) > 1e-9)
        std::cerr << "[점검 실패] 한글 글자 수 계산이 다름\n";
    if (Evaluator::charAccuracy("a b\r\nc", "abc\f") != 1.0)
        std::cerr << "[점검 실패] 공백/줄바꿈이 비교에 포함됨\n";
    if (Evaluator::charAccuracy("abc", "") != 0.0 || Evaluator::charAccuracy("a", "xyz") != 0.0)
        std::cerr << "[점검 실패] 정확도가 0 아래로 내려가거나 빈 결과가 0이 아님\n";

    // CBT: 흰 바탕 → 배경 160, 검정 → 160 - 진하기
    Image bw(2, 1, 255);
    for (int ch = 0; ch < 3; ++ch) bw.set(1, 0, ch, 0);
    Image lv = cbt::toScreenLevels(bw, 50, 2, 1);
    if (cbt::gray(lv, 0, 0) != 160 || cbt::gray(lv, 1, 0) != 110)
        std::cerr << "[점검 실패] CBT 밝기 변환이 다름\n";

    // CBT: 진짜 글은 왼쪽 네모, 가짜 글은 오른쪽 네모 (서로 안 겹침)
    Image realImg(60, 30, 255), decoyImg(60, 30, 255);
    for (int y = 10; y < 20; ++y)
        for (int x = 5; x < 25; ++x) {
            for (int ch = 0; ch < 3; ++ch) realImg.set(x, y, ch, 0);
            for (int ch = 0; ch < 3; ++ch) decoyImg.set(x + 30, y, ch, 0);
        }
    // 타일을 끄면 A장은 순수한 가짜 글: 진짜 글 0%, 가짜 글 100%
    FramePair fp = DecoySplitter(50, decoyImg, false).split(realImg);
    LeakReport lr = CbtEvaluator::measure(fp, 50);
    if (lr.maxAverageError != 0.0) std::cerr << "[점검 실패] 가짜 글 교대의 평균이 진짜 글과 다름\n";
    if (std::fabs(lr.realInHuman - 1.0) > 1e-9) std::cerr << "[점검 실패] 사람 눈에 진짜 글이 덜 보임\n";
    if (std::fabs(lr.realInA) > 1e-9 || std::fabs(lr.decoyInA - 1.0) > 1e-9)
        std::cerr << "[점검 실패] 타일 끔에서 A장이 순수한 가짜 글이 아님\n";
    // 진하기 최대(70)에서도 값이 잘리지 않아야 평균이 유지됨
    if (CbtEvaluator::measure(DecoySplitter(70, decoyImg, true, 7).split(realImg), 70)
            .maxAverageError != 0.0)
        std::cerr << "[점검 실패] 진하기 70에서 값이 잘림\n";
    if (CbtEvaluator::measure(NoiseSplitter(70, 3).split(realImg), 70).maxAverageError != 0.0)
        std::cerr << "[점검 실패] 노이즈 교대의 평균이 진짜 글과 다름\n";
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
                  << " 6. 찍은 사진의 인식률 측정 (실물 실험용)\n"
                  << " --- CBT 화면 시험용 (불러온 이미지 = 진짜 글) ---\n"
                  << " 7. 프레임 교대 화면 만들기\n"
                  << " 8. 프레임 교대 비교표 (보고서용)\n"
                  << " 0. 종료\n";
        int menu = readInt("선택 > ", 0, 8);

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
                printOcrComparison(original, result);
            } else if (menu == 6) {
                // 이미지를 안 불러와도 됨 — 사진 파일만 있으면 측정 가능
                measurePhotoAccuracy();
            } else if (menu == 7 || menu == 8) {
                if (original.empty()) {
                    std::cout << "먼저 1번으로 진짜 글 이미지를 불러오세요 (예: samples/cbt_real.png).\n";
                    continue;
                }
                if (menu == 7) makeCbtFrames(original);
                else printCbtComparison(original);
            }
        } catch (const std::exception& e) {
            std::cout << "오류: " << e.what() << "\n";
        }
    }

    std::cout << "종료합니다.\n";
    return 0;
}
