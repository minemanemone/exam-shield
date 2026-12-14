// tests/test_main.cpp — 단위 테스트와 원문 삭제 검사 테스트 (외부 라이브러리 없음)
#include "camera.h"
#include "display.h"
#include "exam.h"
#include "experiment.h"
#include "glyph.h"
#include "image.h"
#include "question.h"
#include "sheet.h"

#include <cmath>
#include <filesystem>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {
int g_fail = 0, g_pass = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (cond) {                                                                       \
            ++g_pass;                                                                     \
        } else {                                                                          \
            ++g_fail;                                                                     \
            std::cout << "  실패: " << #cond << "  (" << __FILE__ << ":" << __LINE__ << ")\n"; \
        }                                                                                 \
    } while (0)

void test(const std::string& name, const std::function<void()>& fn) {
    const int before = g_fail;
    try {
        fn();
    } catch (const std::exception& e) {
        ++g_fail;
        std::cout << "  예외: " << e.what() << "\n";
    }
    std::cout << (g_fail == before ? "[통과] " : "[실패] ") << name << "\n";
}

bool contains(const std::string& hay, const std::string& needle) {  // 대소문자 무시
    std::string h, n;
    for (char c : hay) h += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (char c : needle) n += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return h.find(n) != std::string::npos;
}

struct Stats {
    double mean = 0, sd = 0;
    int n = 0;
};
Stats regionStats(const Image& img, const Mask& m, bool inside) {
    Stats s;
    double sum = 0, sq = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (m.at(x, y) == inside) {
                sum += img.at(x, y);
                sq += img.at(x, y) * img.at(x, y);
                ++s.n;
            }
    s.mean = sum / s.n;
    s.sd = std::sqrt(std::max(0.0, sq / s.n - s.mean * s.mean));
    return s;
}
}  // namespace

int main() {
    setupConsole();
    std::cout << "=== 단위 테스트 ===\n";

    test("glyph: 보호 가능 값 판정", [] {
        CHECK(glyph::isProtectableValue("7"));
        CHECK(glyph::isProtectableValue("a3f"));
        CHECK(glyph::isProtectableValue(" 1F "));
        CHECK(!glyph::isProtectableValue(""));
        CHECK(!glyph::isProtectableValue("1234"));
        CHECK(!glyph::isProtectableValue("G1"));
        CHECK(!glyph::isProtectableValue("-1"));
        CHECK(glyph::normalize(" a3f ") == "A3F");
    });

    test("glyph: 마스크 크기와 내용", [] {
        const Mask m = makeMask("7A3", 16);
        CHECK(m.w == (6 * 3 - 1) * 16);
        CHECK(m.h == 7 * 16);
        CHECK(m.count() > 0);
        CHECK(m.count() % (16 * 16) == 0);
        const Mask one = makeMask("1", 1);
        CHECK(one.w == 5 && one.h == 7);
        CHECK(one.at(2, 0) && !one.at(0, 0));  // '1' 의 윗줄 가운데
        bool threw = false;
        try {
            makeMask("XYZ", 16);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
        // 모든 글자 모양이 서로 다르다
        const std::string all = "0123456789ABCDEF";
        for (size_t i = 0; i < all.size(); ++i)
            for (size_t j = i + 1; j < all.size(); ++j)
                CHECK(makeMask(std::string(1, all[i]), 1).bits != makeMask(std::string(1, all[j]), 1).bits);
    });

    test("image: 연산자, 블러, 확대/축소", [] {
        Image a(4, 3, 1.0f), b(4, 3, 0.25f);
        a += b;
        CHECK(std::fabs(a.at(2, 1) - 1.25f) < 1e-6f);
        Image c = a - b;
        CHECK(std::fabs(c.at(0, 0) - 1.0f) < 1e-6f);
        c *= 3.0f;
        CHECK(std::fabs(c.at(3, 2) - 3.0f) < 1e-6f);
        CHECK(std::fabs(Image(9, 9, 0.7f).blur3().at(4, 4) - 0.7f) < 1e-6f);
        CHECK(std::fabs(Image(9, 9, 0.7f).boxBlur(3).at(0, 0) - 0.7f) < 1e-5f);
        Image d(3, 2);
        d.at(1, 1) = 5;
        const Image up = d.scaled(2);
        CHECK(up.width() == 6 && up.height() == 4 && up.at(3, 3) == 5);
        CHECK(up.downscaled(2).at(1, 1) == 5);
        bool threw = false;
        try {
            a += Image(2, 2);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
    });

    test("image: BMP/GIF 저장", [] {
        std::filesystem::create_directories("tests/tmp");
        Image img(10, 6, 0.5f);
        CHECK(img.saveBMP("tests/tmp/t.bmp"));
        CHECK(std::filesystem::file_size("tests/tmp/t.bmp") == 54 + 32 * 6);
        {
            GifWriter g("tests/tmp/t.gif", 10, 6, 4);
            CHECK(g.ok());
            g.addFrame(img);
        }
        const std::string gif = sheetutil::readFile("tests/tmp/t.gif");
        CHECK(gif.compare(0, 6, "GIF89a") == 0 && gif.back() == ';');
    });

    test("display: 한 프레임만 보면 안팎 통계가 같다", [] {
        DisplayConfig cfg;
        cfg.seed = 99;
        MotionDisplay d(cfg, "8B0");
        for (long k : {0L, 7L, 61L, 1234L}) {
            const Image f = d.frame(k);
            const Stats in = regionStats(f, d.mask(), true), out = regionStats(f, d.mask(), false);
            CHECK(std::fabs(in.mean - out.mean) < 0.04);
            CHECK(std::fabs(in.sd - out.sd) < 0.04);
            CHECK(std::fabs(out.sd - cfg.texAmp) < 0.02);
        }
    });

    test("display: 블록 단위 이동 (2x2 블록 안은 항상 같은 값)", [] {
        DisplayConfig cfg;
        MotionDisplay d(cfg, "5E");
        for (long k = 0; k < 30; k += 7) {
            const Image f = d.frame(k);
            bool aligned = true;
            for (int y = 0; y + 1 < f.height() && aligned; y += 2)
                for (int x = 0; x + 1 < f.width() && aligned; x += 2) {
                    const float v = f.at(x, y);
                    aligned = f.at(x + 1, y) == v && f.at(x, y + 1) == v && f.at(x + 1, y + 1) == v;
                }
            CHECK(aligned);
        }
    });

    test("display: 안쪽만 움직이고 바깥은 정지", [] {
        DisplayConfig cfg;
        MotionDisplay d(cfg, "4");
        const Image a = d.frame(0), b = d.frame(12);  // 0.1초 = 4px
        int inChanged = 0, outChanged = 0, inN = 0;
        for (int y = 0; y < a.height(); ++y)
            for (int x = 0; x < a.width(); ++x) {
                const bool changed = a.at(x, y) != b.at(x, y);
                if (d.mask().at(x, y)) {
                    ++inN;
                    inChanged += changed;
                } else {
                    outChanged += changed;
                }
            }
        CHECK(outChanged == 0);
        CHECK(inChanged > inN / 4);
    });

    test("display: 설계값 기본값과 경고", [] {
        DisplayConfig cfg;
        CHECK(cfg.hz == 120 && cfg.speed == 40 && std::fabs(cfg.texAmp - 0.30) < 1e-12 && cfg.block == 2);
        CHECK(!cfg.soft && !cfg.decoy && cfg.background == Background::Static && cfg.blockStep);
        CHECK(cfg.validate().empty());
        DisplayConfig bad = cfg;
        bad.speed = 80;
        bad.block = 1;
        CHECK(bad.validate().size() >= 2);
    });

    test("camera: JPEG 흉내와 촬영 범위", [] {
        const Image flat(16, 16, 100.0f);
        const Image j = jpeg::roundTrip(flat, 75);
        CHECK(std::fabs(j.at(5, 5) - 100.0f) < 1.0f);
        DisplayConfig cfg;
        MotionDisplay d(cfg, "1");
        std::mt19937 rng(3);
        const Image p = CameraModel().capture(d, 0.5, rng);
        CHECK(p.width() == d.width() && p.height() == d.height());
        float lo = 255, hi = 0;
        for (size_t i = 0; i < p.size(); ++i) {
            lo = std::min(lo, p[i]);
            hi = std::max(hi, p[i]);
        }
        CHECK(lo >= 0 && hi <= 255 && hi - lo > 50);
    });

    test("question: {{값|미끼}} 해석과 경고", [] {
        std::mt19937 rng(1);
        int counter = 0;
        const ParsedText p = parseProtected("a {{17|23}} b {{XYZ|1}} c {{f}} d {{9|12}} e {{3", counter, rng);
        CHECK(p.keys.size() == 3);
        CHECK(p.keys[0].real == "17" && p.keys[0].fake == "23" && p.keys[0].marker == markerName(0));
        CHECK(p.keys[1].real == "F" && p.keys[1].fake.size() == 1 && p.keys[1].fake != "F");
        CHECK(p.keys[2].real == "9" && p.keys[2].fake.size() == 1);  // 길이가 다른 미끼는 바뀜
        CHECK(p.text.find("XYZ") != std::string::npos);  // 보호 불가 → 평문
        CHECK(p.text.find("{{3") != std::string::npos);  // 닫히지 않음 → 평문
        CHECK(p.warnings.size() == 3);
        CHECK(counter == 3);
        CHECK(markerName(0) == "\xE3\x89\xA0");  // ㉠
        for (int i = 0; i < 60; ++i) {
            const std::string m = markerName(i);
            bool digit = false;
            for (char c : m) digit |= (c >= '0' && c <= '9');
            CHECK(!digit);
        }
    });

    test("question: 문제 파일 읽기와 채점", [] {
        std::vector<std::string> w;
        auto qs = loadQuestions("data/questions.txt", &w);
        CHECK(qs.size() == 3);
        CHECK(w.empty());
        CHECK(qs[0]->kind() == "객관식" && qs[0]->check("2") && !qs[0]->check("1"));
        CHECK(qs[0]->keys.size() == 2 && qs[0]->prompt.find("17") == std::string::npos);
        CHECK(qs[1]->check(" 31 ") && !qs[1]->check("30"));
    });

    test("sheet: 값 창 부호화 왕복, 부호에 0-9/A-F 없음", [] {
        for (const std::string v : {"7", "A3F", "00", "FFF"}) {
            const Mask m = makeMask(v, 1);
            const std::string code = SheetConverter::encodeMask(m, 12345);
            for (char c : code) CHECK(c >= 'g' && c <= 'v');
            CHECK(SheetConverter::decodeMask(code, m.w, m.h, 12345).bits == m.bits);
        }
    });

    test("원문 삭제 검사: 감시값이 출력물 어디에도 없다", [] {
        // 다른 곳에 우연히 나올 수 없는 감시값을 보호 대상으로 둔다
        const std::vector<std::string> sentinels = {"A7F", "D0C", "B5E", "C4A", "F2B"};
        std::string src = "@title 원문 삭제 검사\n첫째 {{A7F|123}} 둘째 {{D0C}}\n";
        src += "셋째 줄 {{b5e|9A9}} 와 {{C4A}}\n@image data:image/png;base64,iVBORw0KGgo=\n@keys {{F2B}}\n끝.\n";
        SheetConverter conv(DisplayConfig{}, 4242);
        const ConvertedSheet s = conv.convert(src);
        CHECK(s.keys.size() == 5);
        const std::string dir = "tests/tmp/out";
        const ConversionReport rep = conv.writeOutputs(s, dir, "web/exam.html");
        for (const std::string& e : rep.errors) std::cout << "    " << e << "\n";
        CHECK(rep.ok);
        const std::string html = sheetutil::readFile(dir + "/exam.html");
        const std::string txt = sheetutil::readFile(dir + "/exam_sheet.txt");
        const std::string key = sheetutil::readFile(dir + "/answer_key.csv");
        const std::string report = sheetutil::readFile(dir + "/conversion_report.txt");
        for (const std::string& v : sentinels) {
            CHECK(!contains(html, v));
            CHECK(!contains(txt, v));
            CHECK(!contains(report, v));
            CHECK(contains(key, v));  // 정답표에는 있어야 함
        }
        const std::string tmpl = sheetutil::readFile("web/exam.html");
        const size_t at = tmpl.find(SheetConverter::kPlaceholder);
        const std::string suffix = tmpl.substr(at + std::string(SheetConverter::kPlaceholder).size());
        const std::string blob = html.substr(at, html.size() - at - suffix.size());
        for (const ProtectedKey& k : s.keys) {
            CHECK(html.find("\"marker\":\"" + k.marker + "\"") != std::string::npos);
            CHECK(sheetutil::countToken(sheetutil::jsonStringValues(blob), k.fake) == 0);  // 미끼 값도 넣지 않는다
        }
        CHECK(txt.find(markerName(0)) != std::string::npos);
        CHECK(html.find(SheetConverter::kPlaceholder) == std::string::npos);
    });

    test("원문 삭제 검사: 값이 남은 출력물은 잡아낸다", [] {
        SheetConverter conv(DisplayConfig{}, 7);
        const ConvertedSheet s = conv.convert("값은 {{2B|3C}} 이다\n");
        const std::string tmpl = sheetutil::readFile("web/exam.html");
        const std::string good = conv.examHTML(s, tmpl);
        CHECK(SheetConverter::leakCheck(s, good, tmpl, s.visibleText()).empty());
        // JSON 안에 원래 값을 몰래 끼워 넣은 출력물
        std::string bad = good;
        bad.replace(bad.find("\"title\":\""), 9, "\"title\":\"2B ");
        CHECK(!SheetConverter::leakCheck(s, bad, tmpl, s.visibleText()).empty());
        // 텍스트 출력에 원래 값이 남은 경우
        CHECK(!SheetConverter::leakCheck(s, good, tmpl, s.visibleText() + "2B\n").empty());
        // 틀 바깥(스크립트)에 값을 넣은 경우
        std::string bad2 = good;
        bad2.insert(0, "<!-- 2B -->");
        CHECK(!SheetConverter::leakCheck(s, bad2, tmpl, s.visibleText()).empty());
    });

    test("원문 삭제 검사: 한 자리 숫자도 오탐 없이 통과, 보호 안 된 같은 값은 알림", [] {
        SheetConverter conv(DisplayConfig{}, 9);
        const ConvertedSheet s = conv.convert("[문제 3] 배열 크기 {{3|5}} 와 3.5 비교\n");
        const std::string tmpl = sheetutil::readFile("web/exam.html");
        std::vector<std::string> notes;
        CHECK(SheetConverter::leakCheck(s, conv.examHTML(s, tmpl), tmpl, s.visibleText(), &notes).empty());
        CHECK(!notes.empty());  // 보호 안 된 '3' 이 본문에 있다는 알림
    });

    test("sheet: 예시 시트 변환", [] {
        SheetConverter conv(DisplayConfig{}, 11);
        const ConvertedSheet s = conv.convertFile("data/sheet.txt");
        CHECK(s.keys.size() == 4);
        CHECK(s.warnings.size() == 2);  // XYZ, 1234
        CHECK(s.visibleText().find("XYZ") != std::string::npos);
    });

    test("공격: 기준선은 읽히고, 보호된 사진 한 장은 우연 근처", [] {
        DisplayConfig cfg;
        Experiment ex(cfg, 40, 5, false);
        DisplayConfig none = cfg;
        none.protection = Protection::None;
        const auto base = ex.run("기준선", "", none, Experiment::camera(1.0 / 125), 1, 0, {specs::single(Feature::Intensity)});
        CHECK(base[0].rate() >= 0.95);
        const auto prot = ex.run("보호", "", cfg, Experiment::camera(1.0 / 500), 1, 0, {specs::single(Feature::Intensity)}, 80);
        std::cout << "    보호된 사진 한 장(밝기, 1/500): " << textfmt::pct(prot[0].rate()) << "\n";
        CHECK(prot[0].rate() <= 0.45);
    });

    std::error_code ec;
    std::filesystem::remove_all("tests/tmp", ec);
    std::cout << "\n결과: 통과 " << g_pass << ", 실패 " << g_fail << "\n";
    return g_fail == 0 ? 0 : 1;
}
