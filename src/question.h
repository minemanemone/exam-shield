#pragma once
// question.h — 문제 클래스와 {{원래값|미끼값}} 표시 해석
#include "glyph.h"

#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

struct ProtectedKey {
    std::string marker;  // ㉠ ㉡ ...
    std::string real;    // 원래 값 (정답표에만 저장)
    std::string fake;    // 미끼 값 (미끼 기능과 공격 시뮬레이션 후보에 쓰임)
};

// 0번 → ㉠, 13번 → ㉭, 14번 → ㉮ ... 27번 → ㉻, 그 뒤는 ㉠' ㉡' ...
// 표시에 숫자를 쓰지 않는다: 숫자가 들어가면 원문 삭제 검사와 헷갈린다.
inline std::string markerName(int index) {
    auto utf8 = [](uint32_t cp) {
        std::string s;
        s += static_cast<char>(0xE0 | (cp >> 12));
        s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        s += static_cast<char>(0x80 | (cp & 0x3F));
        return s;
    };
    if (index < 0) index = 0;
    const int base = index % 28;
    const uint32_t cp = base < 14 ? 0x3260U + static_cast<uint32_t>(base) : 0x326EU + static_cast<uint32_t>(base - 14);
    return utf8(cp) + std::string(static_cast<size_t>(index / 28), '\'');
}

inline std::string randomValue(int len, bool digitsOnly, std::mt19937& rng) {
    static const char* kHex = "0123456789ABCDEF";
    std::uniform_int_distribution<int> d(0, digitsOnly ? 9 : 15);
    std::string s;
    for (int i = 0; i < len; ++i) s += kHex[d(rng)];
    return s;
}

// 원래 값과 길이·문자 종류가 같고 값은 다른 미끼
inline std::string randomFake(const std::string& real, std::mt19937& rng) {
    bool digits = true;
    for (char c : real)
        if (c < '0' || c > '9') digits = false;
    const int len = static_cast<int>(real.size());
    if (len == 0) return "0";
    for (int tries = 0; tries < 100; ++tries) {
        std::string f = randomValue(len, digits, rng);
        if (f != real) return f;
    }
    return real == "0" ? "1" : "0";
}

struct ParsedText {
    std::string text;                   // {{...}} 가 표시로 바뀐 글
    std::vector<ProtectedKey> keys;
    std::vector<std::string> warnings;
};

// src 안의 {{real|fake}} 를 찾아 표시로 바꾼다.
//   - real 이 0-9/A-F 최대 maxChars 글자가 아니면 보호하지 않고 평문으로 남기고 경고
//   - fake 가 없거나 잘못되면 무작위로 만든다
// counter: 다음에 쓸 표시 번호 (여러 블록에 걸쳐 이어짐)
inline ParsedText parseProtected(const std::string& src, int& counter, std::mt19937& rng,
                                 int maxChars = glyph::kDefaultMaxChars, int lineBase = 1) {
    ParsedText out;
    size_t pos = 0;
    auto lineOf = [&](size_t p) {
        int line = lineBase;
        for (size_t i = 0; i < p && i < src.size(); ++i)
            if (src[i] == '\n') ++line;
        return line;
    };
    while (pos < src.size()) {
        const size_t open = src.find("{{", pos);
        if (open == std::string::npos) {
            out.text += src.substr(pos);
            break;
        }
        out.text += src.substr(pos, open - pos);
        const size_t close = src.find("}}", open + 2);
        const size_t nl = src.find('\n', open + 2);
        if (close == std::string::npos || (nl != std::string::npos && nl < close)) {
            out.warnings.push_back(std::to_string(lineOf(open)) + "줄: '{{' 가 닫히지 않음 — 평문으로 둠");
            out.text += "{{";
            pos = open + 2;
            continue;
        }
        const std::string inner = src.substr(open + 2, close - open - 2);
        const size_t bar = inner.find('|');
        const std::string realRaw = bar == std::string::npos ? inner : inner.substr(0, bar);
        const std::string fakeRaw = bar == std::string::npos ? "" : inner.substr(bar + 1);
        const std::string real = glyph::normalize(realRaw);
        if (!glyph::isProtectableValue(real, maxChars)) {
            out.warnings.push_back(std::to_string(lineOf(open)) + "줄: '" + realRaw +
                                   "' 는 보호할 수 없음 (0-9, A-F, 최대 " + std::to_string(maxChars) +
                                   "글자) — 평문으로 둠");
            out.text += realRaw;
            pos = close + 2;
            continue;
        }
        std::string fake = glyph::normalize(fakeRaw);
        if (fake.empty()) {
            fake = randomFake(real, rng);
        } else if (!glyph::isProtectableValue(fake, maxChars) || fake.size() != real.size() || fake == real) {
            out.warnings.push_back(std::to_string(lineOf(open)) + "줄: 미끼 '" + fakeRaw +
                                   "' 가 맞지 않음 (원래 값과 길이가 같고 값이 달라야 함) — 무작위로 바꿈");
            fake = randomFake(real, rng);
        }
        ProtectedKey k{markerName(counter++), real, fake};
        out.text += k.marker;
        out.keys.push_back(k);
        pos = close + 2;
    }
    return out;
}

// ---------------------------------------------------------------- 문제 클래스

class Question {
public:
    virtual ~Question() = default;
    virtual std::string kind() const = 0;
    virtual bool check(const std::string& answer) const = 0;
    virtual std::string correctAnswer() const = 0;
    virtual void show(std::ostream& out) const { out << prompt << "\n"; }

    int id = 0;
    std::string prompt;               // 표시(㉠…)가 들어간 문제 본문
    std::vector<ProtectedKey> keys;   // 이 문제의 보호 값
    double points = 1.0;
};

class MultipleChoice : public Question {
public:
    std::vector<std::string> choices;
    int correct = 1;  // 1부터

    std::string kind() const override { return "객관식"; }
    void show(std::ostream& out) const override {
        Question::show(out);
        for (size_t i = 0; i < choices.size(); ++i) out << "  " << (i + 1) << ") " << choices[i] << "\n";
    }
    bool check(const std::string& answer) const override {
        try {
            return std::stoi(glyph::normalize(answer)) == correct;
        } catch (...) {
            return false;
        }
    }
    std::string correctAnswer() const override { return std::to_string(correct); }
};

class ShortAnswer : public Question {
public:
    std::string answer;

    std::string kind() const override { return "단답형"; }
    bool check(const std::string& a) const override { return glyph::normalize(a) == glyph::normalize(answer); }
    std::string correctAnswer() const override { return answer; }
};

// questions.txt 형식
//   # 주석
//   [MC] 또는 [SA]       새 문제 시작
//   Q: 본문 ({{17|23}} 처럼 보호 값 표시)
//   C: 보기 (객관식, 여러 줄)
//   A: 정답 (객관식은 보기 번호)
//   P: 배점 (생략하면 1)
inline std::vector<std::unique_ptr<Question>> loadQuestions(const std::string& path,
                                                            std::vector<std::string>* warnings = nullptr,
                                                            uint32_t seed = 12345) {
    std::vector<std::unique_ptr<Question>> qs;
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("문제 파일을 열 수 없음: " + path);
    std::mt19937 rng(seed);
    std::string line;
    int lineNo = 0;
    auto warn = [&](const std::string& w) {
        if (warnings) warnings->push_back(w);
    };
    Question* cur = nullptr;
    while (std::getline(in, line)) {
        ++lineNo;
        if (lineNo == 1 && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line == "[MC]" || line == "[SA]") {
            if (line == "[MC]")
                qs.push_back(std::make_unique<MultipleChoice>());
            else
                qs.push_back(std::make_unique<ShortAnswer>());
            cur = qs.back().get();
            cur->id = static_cast<int>(qs.size());
            continue;
        }
        if (!cur || line.size() < 2 || line[1] != ':') {
            warn(path + ":" + std::to_string(lineNo) + " 해석할 수 없는 줄 — 무시");
            continue;
        }
        std::string body = line.substr(2);
        if (!body.empty() && body[0] == ' ') body.erase(0, 1);
        const char tag = line[0];
        if (tag == 'Q' || tag == 'C') {
            int counter = static_cast<int>(cur->keys.size());
            ParsedText p = parseProtected(body, counter, rng, glyph::kDefaultMaxChars, lineNo);
            for (const std::string& w : p.warnings) warn(path + ":" + w);
            cur->keys.insert(cur->keys.end(), p.keys.begin(), p.keys.end());
            if (tag == 'Q') {
                cur->prompt += (cur->prompt.empty() ? "" : "\n") + p.text;
            } else if (auto* mc = dynamic_cast<MultipleChoice*>(cur)) {
                mc->choices.push_back(p.text);
            } else {
                warn(path + ":" + std::to_string(lineNo) + " 단답형에는 보기(C:)가 없음 — 무시");
            }
        } else if (tag == 'A') {
            if (auto* mc = dynamic_cast<MultipleChoice*>(cur)) {
                try {
                    mc->correct = std::stoi(body);
                } catch (...) {
                    warn(path + ":" + std::to_string(lineNo) + " 객관식 정답은 보기 번호여야 함");
                }
            } else if (auto* sa = dynamic_cast<ShortAnswer*>(cur)) {
                sa->answer = body;
            }
        } else if (tag == 'P') {
            try {
                cur->points = std::stod(body);
            } catch (...) {
                warn(path + ":" + std::to_string(lineNo) + " 배점이 숫자가 아님");
            }
        } else {
            warn(path + ":" + std::to_string(lineNo) + " 알 수 없는 태그 '" + std::string(1, tag) + "'");
        }
    }
    for (const auto& q : qs)
        if (auto* mc = dynamic_cast<MultipleChoice*>(q.get()))
            if (mc->correct < 1 || mc->correct > static_cast<int>(mc->choices.size()))
                warn("문제 " + std::to_string(mc->id) + ": 정답 번호가 보기 범위를 벗어남");
    return qs;
}
