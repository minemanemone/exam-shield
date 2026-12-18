// main.cpp - AI 안경 방지 시험 시스템 (C++17, 표준 라이브러리만 사용)
#include <iostream>
#include <string>
#include "exam.h"
#include "experiment.h"
#include "sheet.h"
#include "importer.h"
#include "server.h"

// 편집기에서 만든 문제지({{원래값|미끼값}} 표시)를 변환해서 보여 주고, 보호 값마다 AI 촬영 공격을 시뮬레이션
static void runSheet(const std::string& path, const std::string& outDir, bool interactive) {
    ConvertedSheet sh = SheetConverter::load(path);
    std::cout << "\n===== 변환된 문제지 (보호 값은 기호로 바뀜) =====\n" << sh.text << "\n\n";
    for (const auto& w : sh.warnings) std::cout << "[알림] " << w << "\n";
    if (sh.items.empty()) { std::cout << "보호할 값이 없어요.\n"; return; }
    std::cout << "보호 값 " << sh.items.size() << "개: ";
    for (const auto& it : sh.items) std::cout << it.label << " ";
    std::cout << "\n";
    if (interactive) {
        for (const auto& it : sh.items) {
            std::cout << "\n" << it.label << " 값 보기: Enter를 누르면 5초 동안 표시돼요.";
            std::string dummy;
            std::getline(std::cin, dummy);
            playInTerminal(it.key);
        }
    }
    std::vector<std::unique_ptr<Question>> qs;
    for (const auto& it : sh.items) qs.push_back(std::make_unique<ShortAnswer>(it.label, "", it.key));
    runAttack(qs, outDir, 120, 1.0 / 250, 60);
}

static void printMenu() {
    std::cout << "\n===== AI 안경 방지 시험 시스템 =====\n"
              << " 1. 시험 응시 (보호 창 포함)\n"
              << " 2. 문제지 파일 불러와 변환 (PDF · Word · 텍스트)\n"
              << " 3. AI 안경 촬영 공격 시뮬레이션\n"
              << " 4. 노출 시간별 실험 표\n"
              << " 5. 보호 화면 미리보기\n"
              << " 6. 프레임 교대 시뮬레이션 (메인 방식 1)\n"
              << " 7. 프레임 교대 화면 보기 (메인 방식 1)\n"
              << " 8. 종료\n"
              << " 9. 웹 화면으로 문제지 변환 (서버 시작)\n"
              << "선택: ";
}

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(true);
    const std::string dataFile = "data/questions.txt", outDir = "results";
    try {
        if (argc > 1 && std::string(argv[1]) == "--serve") { WebServer(argc > 2 ? std::atoi(argv[2]) : 8080).run(); return 0; }
        Exam exam(loadQuestions(dataFile));
        if (exam.questions().empty()) throw std::runtime_error("문제가 하나도 없어요");

        // 명령줄 옵션: 메뉴 없이 바로 실행
        if (argc > 1) {
            const std::string a = argv[1];
            if (a == "--attack") { runAttack(exam.questions(), outDir, 120, 1.0 / 250, 60); return 0; }
            if (a == "--import" && argc > 2) {
                if (!importDocument(argv[2], "data/sheet.txt", std::cin, std::cout)) return 1;
                runSheet("data/sheet.txt", outDir, false);
                return 0;
            }
            if (a == "--sheet") { runSheet(argc > 2 ? argv[2] : "data/sheet.txt", outDir, false); return 0; }
            if (a == "--alternate") { runAlternationStudy(exam.questions(), outDir + "/alternation.csv", 120, 30); return 0; }
            if (a == "--decoy") { runDecoyStudy(outDir + "/decoy_study.csv", 120); return 0; }
            if (a == "--experiment") { runExperiment(outDir + "/experiment.csv", 60); return 0; }
            if (a == "--demo") {
                runAttack(exam.questions(), outDir, 120, 1.0 / 250, 60);
                runExperiment(outDir + "/experiment.csv", 40);
                return 0;
            }
        }

        std::string line;
        while (true) {
            printMenu();
            if (!std::getline(std::cin, line)) break;
            if (line == "1") {
                std::cout << "이름: ";
                std::string name;
                std::getline(std::cin, name);
                ExamResult r = exam.run(name, std::cin, true);
                std::cout << "\n" << r.name << " 님 점수: " << r.correct << " / " << r.total << "\n";
                Exam::save(r, outDir + "/scores.csv");
            } else if (line == "2") {
                std::cout << "문제지 파일 경로 (PDF, docx, txt / 그냥 Enter면 data/sheet.txt): ";
                std::string path;
                std::getline(std::cin, path);
                if (path.empty()) path = "data/sheet.txt";
                else if (!importDocument(path, "data/sheet.txt", std::cin, std::cout)) continue;
                runSheet("data/sheet.txt", outDir, true);
            } else if (line == "3") {
                runAttack(exam.questions(), outDir, 120, 1.0 / 250, 60);
            } else if (line == "4") {
                runExperiment(outDir + "/experiment.csv", 60);
            } else if (line == "5") {
                playInTerminal(ProtectedKey{"B2", "D4"}, 6.0);
            } else if (line == "6") {
                runAlternationStudy(exam.questions(), outDir + "/alternation.csv", 120, 30);
            } else if (line == "7") {
                playAlternating("380", "120");
            } else if (line == "9") {
                WebServer().run();
            } else if (line == "8") {
                break;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "오류: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
