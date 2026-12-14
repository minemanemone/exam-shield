#pragma once
// sheet.h — {{원래값|미끼값}} 표시가 들어간 텍스트 시트를 시험 화면(exam.html)과 정답표로 변환
//
// 시트 형식 (web/editor.html 이 내보냄, 손으로 써도 됨)
//   @title 제목
//   @# 주석
//   @image data:image/png;base64,...   값 영역을 이미 칠해 지운 페이지 그림 (스캔본/레이아웃 유지용)
//   @keys {{17|23}} {{4|9}}           그림 안에 있던 보호 값 (본문에는 표시만 나오지 않음)
//   @@...                             '@' 로 시작하는 평문 줄
//   그 밖의 줄                         본문. {{17|23}} 은 ㉠ 으로 바뀌고 17 은 출력물에서 사라진다.
#include "display.h"
#include "question.h"

#include <cctype>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

struct SheetBlock {
    enum class Kind { Text, Image, Keys };
    Kind kind = Kind::Text;
    std::string content;               // 본문(표시 포함) 또는 data URI
    std::vector<std::string> markers;  // Keys 블록의 표시들
};

struct ConvertedSheet {
    std::string title = "시험지";
    std::vector<SheetBlock> blocks;
    std::vector<ProtectedKey> keys;
    std::vector<std::string> warnings;

    // 시험 화면에 글자로 보이는 모든 것 (그림 제외). exam_sheet.txt 와 똑같다.
    std::string visibleText() const {
        std::string s = title + "\n\n";
        int img = 0;
        for (const SheetBlock& b : blocks) {
            if (b.kind == SheetBlock::Kind::Text) {
                s += b.content + "\n";
            } else if (b.kind == SheetBlock::Kind::Image) {
                s += "[그림 " + markerName(img++) + "]\n";
            } else {
                for (size_t i = 0; i < b.markers.size(); ++i) s += (i ? " " : "") + b.markers[i];
                s += "\n";
            }
        }
        return s;
    }
    int imageCount() const {
        int n = 0;
        for (const SheetBlock& b : blocks) n += b.kind == SheetBlock::Kind::Image;
        return n;
    }
};

struct ConversionReport {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> notes;
};

namespace sheetutil {

inline std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("파일을 열 수 없음: " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

inline bool writeFile(const std::string& path, const std::string& data) {
    std::ofstream o(path, std::ios::binary);
    if (!o) return false;
    o << data;
    return static_cast<bool>(o);
}

inline std::string jsonEscape(const std::string& s) {
    std::string r;
    r.reserve(s.size() + 8);
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
            case '"': r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n"; break;
            case '\r': break;
            case '\t': r += "\\t"; break;
            case '/': r += (i > 0 && s[i - 1] == '<') ? "\\/" : "/"; break;  // </script> 방지
            default:
                if (c < 0x20) {
                    r += ' ';
                } else {
                    r += static_cast<char>(c);
                }
        }
    }
    return r;
}

// 글자 경계를 지키는 토큰 개수 (대소문자 무시). "17" 은 "170" 이나 "x17" 안에서는 세지 않는다.
inline int countToken(const std::string& hay, const std::string& needle) {
    if (needle.empty() || hay.size() < needle.size()) return 0;
    auto up = [](unsigned char c) { return static_cast<char>(std::toupper(c)); };
    auto word = [](unsigned char c) { return c < 0x80 && std::isalnum(c); };
    std::string n;
    for (char c : needle) n += up(static_cast<unsigned char>(c));
    int count = 0;
    for (size_t i = 0; i + n.size() <= hay.size(); ++i) {
        bool eq = true;
        for (size_t j = 0; j < n.size() && eq; ++j) eq = up(static_cast<unsigned char>(hay[i + j])) == n[j];
        if (!eq) continue;
        const bool leftOk = i == 0 || !word(static_cast<unsigned char>(hay[i - 1]));
        const bool rightOk = i + n.size() == hay.size() || !word(static_cast<unsigned char>(hay[i + n.size()]));
        if (leftOk && rightOk) ++count;
    }
    return count;
}

// JSON 안의 문자열 "값"만 모은다 (키, 숫자, "code"/"src" 값은 뺀다). 원문 삭제 검사용.
inline std::string jsonStringValues(const std::string& json) {
    std::string out, lastKey;
    size_t i = 0;
    while (i < json.size()) {
        if (json[i] != '"') {
            ++i;
            continue;
        }
        std::string str;
        ++i;
        while (i < json.size() && json[i] != '"') {
            if (json[i] == '\\' && i + 1 < json.size()) {
                const char e = json[i + 1];
                if (e == 'n' || e == 't' || e == 'r') str += ' ';
                else if (e == 'u') { str += ' '; i += 4; }
                else str += e;
                i += 2;
            } else {
                str += json[i++];
            }
        }
        ++i;  // 닫는 따옴표
        size_t j = i;
        while (j < json.size() && std::isspace(static_cast<unsigned char>(json[j]))) ++j;
        if (j < json.size() && json[j] == ':') {
            lastKey = str;
        } else if (lastKey != "code" && lastKey != "src") {
            out += str;
            out += '\n';
        }
    }
    return out;
}

inline bool validDataUri(const std::string& s) {
    static const std::string kPrefixes[] = {"data:image/png;base64,", "data:image/jpeg;base64,", "data:image/webp;base64,"};
    for (const std::string& p : kPrefixes) {
        if (s.compare(0, p.size(), p) != 0) continue;
        for (size_t i = p.size(); i < s.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if (!(std::isalnum(c) || c == '+' || c == '/' || c == '=')) return false;
        }
        return s.size() > p.size();
    }
    return false;
}

inline uint32_t xorshift(uint32_t& s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

}  // namespace sheetutil

class SheetConverter {
public:
    static constexpr const char* kPlaceholder = "/*EXAM_DATA*/null";

    // seed = 0 이면 매번 다른 난수 (실사용), 아니면 재현 가능 (테스트)
    explicit SheetConverter(DisplayConfig cfg = {}, uint32_t seed = 0) : cfg_(cfg), seed_(seed) {}

    ConvertedSheet convert(const std::string& source) const {
        std::mt19937 rng(seed_ ? seed_ : std::random_device{}());
        ConvertedSheet out;
        std::string src = source;
        if (src.compare(0, 3, "\xEF\xBB\xBF") == 0) src.erase(0, 3);

        int counter = 0;
        std::string pending;
        int pendingLine = 1, lineNo = 0;
        auto flush = [&]() {
            if (pending.empty()) return;
            if (pending.back() == '\n') pending.pop_back();
            ParsedText p = parseProtected(pending, counter, rng, cfg_.maxChars, pendingLine);
            out.keys.insert(out.keys.end(), p.keys.begin(), p.keys.end());
            out.warnings.insert(out.warnings.end(), p.warnings.begin(), p.warnings.end());
            out.blocks.push_back({SheetBlock::Kind::Text, p.text, {}});
            pending.clear();
        };

        std::istringstream in(src);
        std::string line;
        while (std::getline(in, line)) {
            ++lineNo;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.compare(0, 2, "@#") == 0) continue;
            if (line.compare(0, 2, "@@") == 0) line.erase(0, 1);
            else if (line.compare(0, 7, "@title ") == 0) {
                out.title = line.substr(7);
                if (out.title.find("{{") != std::string::npos) {
                    out.warnings.push_back(std::to_string(lineNo) + "줄: 제목에는 보호 값을 쓸 수 없음 — 표시를 지움");
                    int dummy = 0;
                    std::mt19937 r2(1);
                    ParsedText p = parseProtected(out.title, dummy, r2, cfg_.maxChars, lineNo);
                    std::string t = p.text;
                    for (const ProtectedKey& k : p.keys) {
                        const size_t at = t.find(k.marker);
                        if (at != std::string::npos) t.replace(at, k.marker.size(), "□");
                    }
                    out.title = t;
                }
                continue;
            } else if (line.compare(0, 7, "@image ") == 0) {
                flush();
                const std::string uri = line.substr(7);
                if (sheetutil::validDataUri(uri))
                    out.blocks.push_back({SheetBlock::Kind::Image, uri, {}});
                else
                    out.warnings.push_back(std::to_string(lineNo) + "줄: 그림 데이터가 올바르지 않음 — 건너뜀");
                continue;
            } else if (line.compare(0, 6, "@keys ") == 0) {
                flush();
                ParsedText p = parseProtected(line.substr(6), counter, rng, cfg_.maxChars, lineNo);
                out.warnings.insert(out.warnings.end(), p.warnings.begin(), p.warnings.end());
                SheetBlock b{SheetBlock::Kind::Keys, "", {}};
                for (const ProtectedKey& k : p.keys) b.markers.push_back(k.marker);
                out.keys.insert(out.keys.end(), p.keys.begin(), p.keys.end());
                std::string rest = p.text;
                for (const ProtectedKey& k : p.keys) {
                    const size_t at = rest.find(k.marker);
                    if (at != std::string::npos) rest.erase(at, k.marker.size());
                }
                for (char c : rest)
                    if (!std::isspace(static_cast<unsigned char>(c))) {
                        out.warnings.push_back(std::to_string(lineNo) + "줄: @keys 줄의 보호 값이 아닌 글은 버림");
                        break;
                    }
                if (!b.markers.empty()) out.blocks.push_back(b);
                continue;
            }
            if (pending.empty()) pendingLine = lineNo;
            pending += line + "\n";
        }
        flush();
        if (out.keys.empty()) out.warnings.push_back("보호된 값이 하나도 없음");
        return out;
    }

    ConvertedSheet convertFile(const std::string& path) const { return convert(sheetutil::readFile(path)); }

    // 글자 마스크(폰트 픽셀 단위)를 숫자·A-F 가 아닌 글자(g..v)로 부호화. 원문 값이 문자열로 남지 않게 한다.
    // 주의: 암호가 아니다. exam.html 파일 자체를 손에 넣고 코드를 읽는 사람은 풀 수 있다.
    static std::string encodeMask(const Mask& m, uint32_t nonce) {
        uint32_t s = nonce | 1U;
        std::string out;
        int nib = 0, n = 0;
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x) {
                const int bit = (m.at(x, y) ? 1 : 0) ^ static_cast<int>(sheetutil::xorshift(s) >> 31);
                nib = (nib << 1) | bit;
                if (++n == 4) {
                    out += static_cast<char>('g' + nib);
                    nib = n = 0;
                }
            }
        if (n > 0) out += static_cast<char>('g' + (nib << (4 - n)));
        return out;
    }

    static Mask decodeMask(const std::string& code, int w, int h, uint32_t nonce) {
        uint32_t s = nonce | 1U;
        Mask m(w, h);
        int i = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x, ++i) {
                const size_t ci = static_cast<size_t>(i / 4);
                const int v = ci < code.size() ? code[ci] - 'g' : 0;
                const int bit = (v >> (3 - i % 4)) & 1;
                m.set(x, y, (bit ^ static_cast<int>(sheetutil::xorshift(s) >> 31)) != 0);
            }
        return m;
    }

    std::string examJSON(const ConvertedSheet& s) const {
        std::mt19937 rng(seed_ ? seed_ * 7919U + 17U : std::random_device{}());
        std::ostringstream j;
        j << "{\"title\":\"" << sheetutil::jsonEscape(s.title) << "\",";
        j << "\"config\":{\"speed\":" << cfg_.speed << ",\"block\":" << cfg_.block << ",\"texAmp\":" << cfg_.texAmp
          << ",\"scale\":" << cfg_.scale << ",\"margin\":" << cfg_.margin << ",\"maxChars\":" << cfg_.maxChars
          << ",\"background\":\""
          << (cfg_.background == Background::Twinkle ? "twinkle" : cfg_.background == Background::Opposite ? "opposite" : "static")
          << "\"},";
        j << "\"blocks\":[";
        for (size_t i = 0; i < s.blocks.size(); ++i) {
            const SheetBlock& b = s.blocks[i];
            if (i) j << ",";
            if (b.kind == SheetBlock::Kind::Text) {
                j << "{\"type\":\"text\",\"text\":\"" << sheetutil::jsonEscape(b.content) << "\"}";
            } else if (b.kind == SheetBlock::Kind::Image) {
                j << "{\"type\":\"image\",\"src\":\"" << b.content << "\"}";
            } else {
                j << "{\"type\":\"keys\",\"markers\":[";
                for (size_t k = 0; k < b.markers.size(); ++k) j << (k ? "," : "") << "\"" << b.markers[k] << "\"";
                j << "]}";
            }
        }
        j << "],\"windows\":[";
        for (size_t i = 0; i < s.keys.size(); ++i) {
            const Mask m = makeMask(s.keys[i].real, 1, cfg_.maxChars);
            const uint32_t nonce = rng() | 1U;
            const uint32_t seed = rng() & 0x7FFFFFFFU;
            j << (i ? "," : "") << "{\"marker\":\"" << s.keys[i].marker << "\",\"fw\":" << m.w << ",\"fh\":" << m.h
              << ",\"nonce\":" << nonce << ",\"seed\":" << seed << ",\"code\":\"" << encodeMask(m, nonce) << "\"}";
        }
        j << "]}";
        return j.str();
    }

    std::string examHTML(const ConvertedSheet& s, const std::string& templateText) const {
        const size_t at = templateText.find(kPlaceholder);
        if (at == std::string::npos) throw std::runtime_error("exam.html 틀에 자리표시 " + std::string(kPlaceholder) + " 가 없음");
        std::string html = templateText;
        html.replace(at, std::string(kPlaceholder).size(), examJSON(s));
        return html;
    }

    static std::string answerKeyCSV(const ConvertedSheet& s) {
        std::string csv = "\xEF\xBB\xBFmarker,real,fake\n";
        for (const ProtectedKey& k : s.keys) csv += k.marker + "," + k.real + "," + k.fake + "\n";
        return csv;
    }

    // 출력물에 원래 값이 남아 있는지 검사. 오류가 하나라도 있으면 exam.html 을 쓰면 안 된다.
    static std::vector<std::string> leakCheck(const ConvertedSheet& s, const std::string& html,
                                              const std::string& templateText, const std::string& sheetTxt,
                                              std::vector<std::string>* notes = nullptr) {
        std::vector<std::string> errors;
        const size_t at = templateText.find(kPlaceholder);
        if (at == std::string::npos) {
            errors.push_back("틀에 자리표시가 없음");
            return errors;
        }
        const std::string prefix = templateText.substr(0, at);
        const std::string suffix = templateText.substr(at + std::string(kPlaceholder).size());
        if (html.size() < prefix.size() + suffix.size() || html.compare(0, prefix.size(), prefix) != 0 ||
            html.compare(html.size() - suffix.size(), suffix.size(), suffix) != 0) {
            errors.push_back("exam.html 이 틀과 다름 (자료 외의 부분이 바뀜)");
            return errors;
        }
        const std::string blob = html.substr(prefix.size(), html.size() - prefix.size() - suffix.size());
        const std::string strings = sheetutil::jsonStringValues(blob);
        const std::string visible = s.visibleText();
        if (sheetTxt != visible) errors.push_back("exam_sheet.txt 가 변환 결과와 다름");

        for (size_t i = blob.find("\"code\":\""); i != std::string::npos; i = blob.find("\"code\":\"", i + 1)) {
            for (size_t k = i + 8; k < blob.size() && blob[k] != '"'; ++k)
                if (blob[k] < 'g' || blob[k] > 'v') {
                    errors.push_back("값 창 부호에 허용되지 않은 글자가 있음");
                    break;
                }
        }
        for (const ProtectedKey& k : s.keys) {
            const int expected = sheetutil::countToken(visible, k.real);
            const int inHtml = sheetutil::countToken(strings, k.real);
            const int inTxt = sheetutil::countToken(sheetTxt, k.real);
            if (inHtml > expected)
                errors.push_back("exam.html 에 원래 값 " + k.marker + " 이 글자로 남아 있음");
            if (inTxt > expected)
                errors.push_back("exam_sheet.txt 에 원래 값 " + k.marker + " 이 글자로 남아 있음");
            if (expected > 0 && notes)
                notes->push_back("주의: " + k.marker + " 의 값과 같은 글자가 보호되지 않은 본문에 " +
                                 std::to_string(expected) + "번 나옴 (문제 번호 등 우연일 수 있음. 같은 값이면 그 자리도 보호하세요)");
        }
        if (notes && s.imageCount() > 0)
            notes->push_back("그림 " + std::to_string(s.imageCount()) +
                             "장은 편집기에서 값 영역을 칠해 지운 것: 글자 검사 대상이 아니므로 눈으로 확인하세요");
        return errors;
    }

    // outDir 에 exam.html, exam_sheet.txt, answer_key.csv, conversion_report.txt 를 쓰고 원문 삭제를 검사한다.
    ConversionReport writeOutputs(const ConvertedSheet& s, const std::string& outDir, const std::string& templatePath) const {
        namespace fs = std::filesystem;
        ConversionReport rep;
        std::error_code ec;
        fs::create_directories(outDir, ec);
        const std::string tmpl = sheetutil::readFile(templatePath);
        const std::string html = examHTML(s, tmpl);
        const std::string htmlPath = (fs::path(outDir) / "exam.html").string();
        const std::string txtPath = (fs::path(outDir) / "exam_sheet.txt").string();
        const std::string keyPath = (fs::path(outDir) / "answer_key.csv").string();
        const std::string repPath = (fs::path(outDir) / "conversion_report.txt").string();

        if (!sheetutil::writeFile(htmlPath, html) || !sheetutil::writeFile(txtPath, s.visibleText()) ||
            !sheetutil::writeFile(keyPath, answerKeyCSV(s))) {
            rep.errors.push_back("출력 파일을 쓸 수 없음: " + outDir);
            return rep;
        }
        // 디스크에서 다시 읽어서 검사 (실제로 남은 파일 기준)
        rep.errors = leakCheck(s, sheetutil::readFile(htmlPath), tmpl, sheetutil::readFile(txtPath), &rep.notes);
        rep.ok = rep.errors.empty();
        if (!rep.ok) fs::remove(htmlPath, ec);

        std::ostringstream r;
        r << "변환 보고서\n제목: " << s.title << "\n보호 값: " << s.keys.size() << "개\n설계값: " << cfg_.describe() << "\n\n";
        r << "[원문 삭제 검사] " << (rep.ok ? "통과" : "실패 — exam.html 을 지움") << "\n";
        for (const std::string& e : rep.errors) r << "  오류: " << e << "\n";
        for (const std::string& n : rep.notes) r << "  " << n << "\n";
        r << "\n[변환 경고]\n";
        if (s.warnings.empty()) r << "  없음\n";
        for (const std::string& w : s.warnings) r << "  " << w << "\n";
        r << "\n시험 기기에는 exam.html 만 옮기세요. answer_key.csv 와 원본 시트는 정답이 들어 있습니다.\n";
        sheetutil::writeFile(repPath, r.str());
        rep.notes.push_back("보고서: " + repPath);
        return rep;
    }

private:
    DisplayConfig cfg_;
    uint32_t seed_;
};
