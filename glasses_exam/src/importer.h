// importer.h - 문제지 파일을 불러와 보호할 값을 찾고, 미끼 값을 만들어 {{원래값|미끼값}} 문제지로 바꿔요
#pragma once
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include "docfile.h"

struct Candidate {
    size_t pos, len;   // 글 안에서의 위치
    std::string value; // 숫자
};

class SheetImporter {
public:
    // 보호하기 좋은 값 찾기: 앞뒤가 숫자가 아닌 1~3자리 숫자 (줄 맨 앞의 "1." 같은 문제 번호는 제외)
    static std::vector<Candidate> findCandidates(const std::string& text) {
        std::vector<Candidate> v;
        size_t i = 0;
        while (i < text.size()) {
            if (!isDigit(text[i])) { i++; continue; }
            size_t e = i;
            while (e < text.size() && isDigit(text[e])) e++;
            const size_t len = e - i;
            const bool lineStart = (i == 0 || text[i - 1] == '\n');
            const bool numbering = lineStart && e < text.size() && (text[e] == '.' || text[e] == ')');
            const bool partOfDecimal = (i > 0 && text[i - 1] == '.') || (e < text.size() && text[e] == '.' && e + 1 < text.size() && isDigit(text[e + 1]));
            if (len <= 3 && !numbering && !partOfDecimal) v.push_back({i, len, text.substr(i, len)});
            i = e;
        }
        return v;
    }

    // 같은 자리 수의 다른 숫자 (원래 값과 모든 자리가 다르고, 맨 앞자리는 0이 아님)
    static std::string makeDecoy(const std::string& real, std::mt19937& rng) {
        std::string f = real;
        for (size_t k = 0; k < f.size(); k++) {
            const int old = f[k] - '0';
            int d;
            do { d = static_cast<int>(rng() % 10); } while (d == old || (k == 0 && f.size() > 1 && d == 0));
            f[k] = static_cast<char>('0' + d);
        }
        return f;
    }

    // 고른 번호(1부터)의 값만 {{원래값|미끼값}} 으로 바꾼 글을 돌려줘요
    static std::string protect(const std::string& text, const std::vector<Candidate>& cand, const std::vector<int>& chosen, unsigned seed = 7) {
        std::mt19937 rng(seed);
        std::string out;
        size_t last = 0;
        for (size_t i = 0; i < cand.size(); i++) {
            bool pick = false;
            for (int c : chosen) if (c == static_cast<int>(i) + 1) pick = true;
            if (!pick) continue;
            out += text.substr(last, cand[i].pos - last);
            out += "{{" + cand[i].value + "|" + makeDecoy(cand[i].value, rng) + "}}";
            last = cand[i].pos + cand[i].len;
        }
        return out + text.substr(last);
    }

    // 후보 번호를 글 안에 [1] [2] ... 로 보여 줘요
    static std::string showNumbered(const std::string& text, const std::vector<Candidate>& cand) {
        std::string out;
        size_t last = 0;
        for (size_t i = 0; i < cand.size(); i++) {
            out += text.substr(last, cand[i].pos + cand[i].len - last);
            out += "[" + std::to_string(i + 1) + "]";
            last = cand[i].pos + cand[i].len;
        }
        return out + text.substr(last);
    }

    static std::vector<int> parseChoice(const std::string& line, int maxN) {
        std::vector<int> v;
        if (!line.empty() && (line[0] == 'a' || line[0] == 'A')) {
            for (int i = 1; i <= maxN; i++) v.push_back(i);
            return v;
        }
        std::istringstream is(line);
        int x;
        while (is >> x) if (x >= 1 && x <= maxN) v.push_back(x);
        return v;
    }

private:
    static bool isDigit(char c) { return c >= '0' && c <= '9'; }
};

// 파일 하나를 불러와서 변환하고 outPath(sheet.txt)에 저장. 성공하면 true
inline bool importDocument(const std::string& path, const std::string& outPath, std::istream& in, std::ostream& out) {
    std::string text = doc::extractText(path);
    // 이미 {{ }} 표시가 들어 있는 파일이면 그대로 사용
    if (text.find("{{") != std::string::npos && text.find("}}") != std::string::npos) {
        std::ofstream(outPath, std::ios::binary) << text;
        out << "이미 보호 표시가 들어 있는 문제지예요. 그대로 사용해요.\n";
        return true;
    }
    // 연속된 빈 줄 정리
    std::string clean;
    int nl = 0;
    for (char c : text) { if (c == '\n') { if (++nl > 2) continue; } else if (c != '\r') nl = 0; if (c != '\r') clean += c; }
    text = clean;
    const auto cand = SheetImporter::findCandidates(text);
    out << "\n===== 불러온 문제지 (" << path << ") =====\n" << SheetImporter::showNumbered(text, cand) << "\n";
    if (cand.empty()) { out << "보호할 만한 숫자를 찾지 못했어요.\n"; return false; }
    out << "\n숫자 뒤의 [번호] 중 숨길 번호를 입력하세요. 예: 1 3   (모두 a, 취소 Enter)\n번호: ";
    std::string line;
    if (!std::getline(in, line)) return false;
    const auto chosen = SheetImporter::parseChoice(line, static_cast<int>(cand.size()));
    if (chosen.empty()) { out << "선택하지 않아서 취소했어요.\n"; return false; }
    const std::string res = SheetImporter::protect(text, cand, chosen);
    std::ofstream f(outPath, std::ios::binary);
    if (!f) throw std::runtime_error("저장할 수 없어요: " + outPath);
    f << res;
    out << "\n" << chosen.size() << "개를 보호해서 " << outPath << " 로 저장했어요.\n";
    return true;
}
