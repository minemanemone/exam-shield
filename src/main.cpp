// main.cpp — AI 안경 커닝 방지 시험지 변환기
//
// 메뉴: 1 시험  2 시트 변환  3 공격 시뮬  4 노출표  5 미리보기  6 종료
// 명령줄로도 실행 가능 (README 참고):
//   exam_guard convert data/sheet.txt [out] [static|twinkle|opposite]
//   exam_guard attack [시행수]     exam_guard table [시행수]     exam_guard compare [시행수]
//   exam_guard all [시행수]        exam_guard preview 7A3          exam_guard exam [data/questions.txt]
#include "camera.h"
#include "display.h"
#include "exam.h"
#include "experiment.h"
#include "glyph.h"
#include "image.h"
#include "question.h"
#include "sheet.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

const char* kTemplate = "web/exam.html";

int toInt(const std::string& s, int def) {
    try {
        return std::stoi(s);
    } catch (...) {
        return def;
    }
}

std::string ask(const std::string& prompt, const std::string& def = "") {
    std::cout << prompt;
    if (!def.empty()) std::cout << " [" << def << "]";
    std::cout << ": " << std::flush;
    std::string s;
    if (!std::getline(std::cin, s)) return def;
    s = glyph::normalize(s) == "" ? def : s;
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}

bool saveNormalized(const Image& img, const std::string& path) {
    float lo = img[0], hi = img[0];
    for (size_t i = 0; i < img.size(); ++i) {
        lo = std::min(lo, img[i]);
        hi = std::max(hi, img[i]);
    }
    return img.saveBMP(path, lo, hi);
}

void printConfigWarnings(const DisplayConfig& c) {
    for (const std::string& w : c.validate()) std::cout << "  [설계값 경고] " << w << "\n";
}

Background parseBackground(const std::string& s) {
    const std::string v = glyph::normalize(s);
    if (v == "TWINKLE") return Background::Twinkle;
    if (v == "OPPOSITE") return Background::Opposite;
    return Background::Static;
}

int cmdConvert(const std::string& sheetPath, const std::string& outDir, Background bg = Background::Static) {
    try {
        DisplayConfig cfg;
        cfg.background = bg;
        std::cout << "값 창 배경: " << backgroundName(bg) << "\n";
        SheetConverter conv(cfg);
        ConvertedSheet s = conv.convertFile(sheetPath);
        std::cout << "시트: " << sheetPath << "\n제목: " << s.title << "\n보호 값 " << s.keys.size() << "개: ";
        for (const ProtectedKey& k : s.keys) std::cout << k.marker << " ";
        std::cout << "\n";
        for (const std::string& w : s.warnings) std::cout << "  [경고] " << w << "\n";
        ConversionReport rep = conv.writeOutputs(s, outDir, kTemplate);
        for (const std::string& e : rep.errors) std::cout << "  [오류] " << e << "\n";
        for (const std::string& n : rep.notes) std::cout << "  " << n << "\n";
        if (!rep.ok) {
            std::cout << "변환 실패: 원문 삭제 검사를 통과하지 못해 exam.html 을 만들지 않았습니다.\n";
            return 2;
        }
        std::cout << "원문 삭제 검사 통과.\n"
                  << "  시험 화면: " << outDir << "/exam.html  (시험 기기에는 이 파일만)\n"
                  << "  정답표:    " << outDir << "/answer_key.csv  (시험 기기에 넣지 마세요)\n"
                  << "  텍스트:    " << outDir << "/exam_sheet.txt\n";
        return 0;
    } catch (const std::exception& e) {
        std::cout << "오류: " << e.what() << "\n";
        return 1;
    }
}

int cmdAttack(int trials) {
    DisplayConfig cfg;
    std::cout << "\n[공격 시뮬레이션] 설계값: " << cfg.describe() << "\n시행 " << trials
              << "회/조건, 후보 4개 중 고르기 (우연 25%)\n";
    const auto t0 = std::chrono::steady_clock::now();
    Experiment ex(cfg, trials);
    const auto rs = ex.attackSuite();
    std::cout << "\n";
    Experiment::printTable(rs, std::cout);
    Experiment::writeCSV(rs, "results/attack_results.csv");
    Experiment::writeMarkdown(rs, "results/attack_results.md", "공격 시뮬레이션 결과",
                              "설계값: " + cfg.describe() + "  \n시행 " + std::to_string(trials) +
                                  "회/조건, 우연 25%. 모든 결과는 시뮬레이션입니다.");
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::cout << "\n저장: results/attack_results.csv, results/attack_results.md (" << static_cast<int>(sec) << "초)\n";
    return 0;
}

int cmdTable(int trials) {
    DisplayConfig cfg;
    Experiment ex(cfg, trials);
    std::cout << "\n[노출 x 주사율 실험] 설계값: " << cfg.describe() << "\n";
    const auto cells = ex.exposureTable(std::cout);
    Experiment::writeCSV(cells, "results/exposure_table.csv");
    Experiment::writeMarkdown(cells, "results/exposure_table.md", "노출 x 주사율 (사진 한 장, 공격 5가지 중 최댓값)",
                              "시행 " + std::to_string(trials) + "회/칸, 우연 25%.");
    std::cout << "저장: results/exposure_table.csv, results/exposure_table.md\n";
    return 0;
}

int cmdCompare(int trials) {
    DisplayConfig cfg;
    Experiment ex(cfg, trials);
    std::cout << "\n[설계 비교] 각 설계에서 공격자가 고를 수 있는 가장 좋은 방법의 성공률\n";
    const auto rows = ex.designComparison(trials);
    std::cout << "\n";
    Experiment::printTable(rows, std::cout);
    Experiment::writeCSV(rows, "results/design_comparison.csv");
    Experiment::writeMarkdown(rows, "results/design_comparison.md", "설계 비교",
                              "시행 " + std::to_string(trials) + "회/조건. 방법 = 여러 공격 중 성공률 최댓값.");
    std::cout << "저장: results/design_comparison.csv, results/design_comparison.md\n";
    return 0;
}

int cmdPreview(const std::string& raw) {
    const std::string value = glyph::normalize(raw);
    DisplayConfig cfg;
    if (!glyph::isProtectableValue(value, cfg.maxChars)) {
        std::cout << "보호할 수 없는 값입니다 (0-9, A-F, 최대 " << cfg.maxChars << "글자).\n";
        return 1;
    }
    std::filesystem::create_directories("out");
    cfg.seed = 7;
    MotionDisplay d(cfg, value);
    std::mt19937 rng(1);
    std::cout << "값 창 " << d.width() << "x" << d.height() << "px, " << cfg.describe() << "\n";
    printConfigWarnings(cfg);

    Image maskImg(d.width(), d.height());
    for (int y = 0; y < d.height(); ++y)
        for (int x = 0; x < d.width(); ++x) maskImg.at(x, y) = d.mask().at(x, y) ? 0.0f : 1.0f;
    maskImg.saveBMP("out/preview_mask.bmp");
    d.frame(0).saveBMP("out/preview_frame.bmp");

    CameraModel cam(Experiment::camera(1.0 / 125));
    const Image photo = cam.capture(d, 1.234, rng);
    photo.saveBMP("out/preview_photo.bmp", 0, 255);

    std::vector<Image> live;
    for (int i = 0; i < 5; ++i) live.push_back(CameraModel(Experiment::camera(1.0 / 60)).capture(d, 2.0 + i, rng));
    saveNormalized(features::compute(Feature::LocalVariance, features::average(live)), "out/preview_live5_variance.bmp");

    std::vector<Image> video;
    for (int i = 0; i < 8; ++i) video.push_back(CameraModel(Experiment::camera(1.0 / 60)).capture(d, 3.0 + i / 30.0, rng));
    saveNormalized(features::temporalDiff(video), "out/preview_video_diff.bmp");

    {
        GifWriter gif("out/preview.gif", d.width(), d.height(), 4);  // 25fps
        for (int i = 0; i < 50; ++i) gif.addFrame(d.frameAt(i * 0.04));
    }
    std::cout << "저장 (out/):\n"
              << "  preview_mask.bmp            글자 마스크 (참고용, 시험 기기에 두지 마세요)\n"
              << "  preview_frame.bmp           화면 한 프레임: 노이즈로만 보여야 정상\n"
              << "  preview_photo.bmp           카메라 사진 시뮬레이션 (1/125초)\n"
              << "  preview.gif                 움직이는 화면 (2초, 25fps): 글자가 보여야 정상\n"
              << "  preview_live5_variance.bmp  1fps 5장 픽셀평균의 국소대비 지도 (공격자 시점)\n"
              << "  preview_video_diff.bmp      30fps 8프레임 차분 지도 (공격자 시점)\n";
    return 0;
}

int cmdExam(const std::string& path) {
    try {
        std::vector<std::string> warnings;
        auto qs = loadQuestions(path, &warnings);
        for (const std::string& w : warnings) std::cout << "  [경고] " << w << "\n";
        if (qs.empty()) {
            std::cout << "문제가 없습니다.\n";
            return 1;
        }
        Exam exam(std::move(qs));
        exam.run(std::cin, std::cout);
        const std::string out = "results/exam_result_" + timestamp() + ".txt";
        std::cout << (exam.saveResult(out) ? "결과 저장: " + out : "결과를 저장하지 못했습니다") << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cout << "오류: " << e.what() << "\n";
        return 1;
    }
}

int menu() {
    while (true) {
        std::cout << "\n==== AI 안경 커닝 방지 시험지 변환기 ====\n"
                  << " 1. 시험 (터미널)\n 2. 시트 변환 (sheet.txt → out/exam.html + 정답표)\n"
                  << " 3. 공격 시뮬레이션 (+ 설계 비교)\n 4. 노출 x 주사율 표\n 5. 미리보기 (BMP/GIF)\n 6. 종료\n";
        const std::string c = ask("선택");
        if (c == "1") cmdExam(ask("문제 파일", "data/questions.txt"));
        else if (c == "2") cmdConvert(ask("시트 파일", "data/sheet.txt"), ask("출력 폴더", "out"),
                                      parseBackground(ask("배경 (static / twinkle / opposite)", "static")));
        else if (c == "3") {
            const int n = toInt(ask("조건당 시행 수", "100"), 100);
            cmdAttack(n);
            if (glyph::normalize(ask("설계 비교도 실행할까요? (y/n)", "y")) == "Y") cmdCompare(std::max(20, n / 2));
        } else if (c == "4") cmdTable(toInt(ask("칸당 시행 수", "100"), 100));
        else if (c == "5") cmdPreview(ask("값 (0-9, A-F, 최대 3글자)", "7A3"));
        else if (c == "6" || c.empty()) return 0;
        else std::cout << "1~6 중에서 고르세요.\n";
    }
}

}  // namespace

int main(int argc, char** argv) {
    setupConsole();
    std::vector<std::string> a(argv + 1, argv + argc);
    if (a.empty()) return menu();
    const std::string& cmd = a[0];
    auto arg = [&](size_t i, const std::string& def) { return a.size() > i ? a[i] : def; };
    if (cmd == "convert") return cmdConvert(arg(1, "data/sheet.txt"), arg(2, "out"), parseBackground(arg(3, "static")));
    if (cmd == "attack") return cmdAttack(toInt(arg(1, "100"), 100));
    if (cmd == "table") return cmdTable(toInt(arg(1, "100"), 100));
    if (cmd == "compare") return cmdCompare(toInt(arg(1, "60"), 60));
    if (cmd == "all") {
        const int n = toInt(arg(1, "100"), 100);
        cmdAttack(n);
        cmdTable(n);
        return cmdCompare(std::max(20, n / 2));
    }
    if (cmd == "preview") return cmdPreview(arg(1, "7A3"));
    if (cmd == "exam") return cmdExam(arg(1, "data/questions.txt"));
    std::cout << "사용법: exam_guard [convert 시트 [출력폴더] [static|twinkle|opposite] | attack [n] | table [n] | compare [n] | all [n] | preview 값 | exam [문제파일]]\n";
    return 1;
}
