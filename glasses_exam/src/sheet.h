// sheet.h - 편집기에서 만든 문제지 파일({{원래값|미끼값}} 표시)을 읽어 보호용 데이터로 변환
#pragma once
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "question.h"

struct SheetItem {
    ProtectedKey key;   // 원래 값과 미끼 값
    std::string label;  // 지문에 대신 표시되는 기호 (㉠, ㉡ ...)
};

struct ConvertedSheet {
    std::string text;              // 보호 값이 ㉠㉡ 같은 기호로 바뀐 응시자용 문제지
    std::vector<SheetItem> items;  // 변환된 보호 값 목록
    std::vector<std::string> warnings;
};

class SheetConverter {
public:
    // C++ 판독/표시 엔진이 지원하는 글자인지 검사 (숫자 0~9, 영문 A~F)
    static bool supported(const std::string& s) {
        if (s.empty() || s.size() > 3) return false;
        for (char c : s)
            if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))) return false;
        return true;
    }

    static ConvertedSheet convert(const std::string& raw) {
        static const char* kMarks[] = {"㉠", "㉡", "㉢", "㉣", "㉤", "㉥", "㉦", "㉧", "㉨", "㉩"};
        ConvertedSheet out;
        size_t i = 0;
        while (i < raw.size()) {
            const size_t open = raw.find("{{", i);
            if (open == std::string::npos) {
                out.text += raw.substr(i);
                break;
            }
            const size_t bar = raw.find('|', open + 2);
            const size_t close = raw.find("}}", open + 2);
            if (close == std::string::npos || bar == std::string::npos || bar > close) {
                out.warnings.push_back("짝이 맞지 않는 표시를 그대로 둠: 위치 " + std::to_string(open));
                out.text += raw.substr(i, open + 2 - i);
                i = open + 2;
                continue;
            }
            out.text += raw.substr(i, open - i);
            std::string real = trim(raw.substr(open + 2, bar - open - 2));
            std::string fake = trim(raw.substr(bar + 1, close - bar - 1));
            if (!supported(real) || !supported(fake)) {
                // 지원하지 않는 글자는 보호하지 않고 원래 글자로 되돌려 두고 알려 줘요.
                out.warnings.push_back("'" + real + "' 은(는) 숫자 0~9, 영문 A~F 3글자 이내만 보호할 수 있어서 그대로 두었어요.");
                out.text += real;
            } else if (out.items.size() >= 10) {
                out.warnings.push_back("보호 값은 최대 10개까지예요. '" + real + "' 은(는) 그대로 두었어요.");
                out.text += real;
            } else {
                const std::string label = kMarks[out.items.size()];
                out.items.push_back({ProtectedKey{upper(real), upper(fake)}, label});
                out.text += label;
            }
            i = close + 2;
        }
        return out;
    }

    static ConvertedSheet load(const std::string& path) {
        std::ifstream f(path);
        if (!f) throw std::runtime_error("문제지 파일을 열 수 없어요: " + path);
        std::stringstream ss;
        ss << f.rdbuf();
        return convert(ss.str());
    }

private:
    static std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? "" : s.substr(a, b - a + 1);
    }
    static std::string upper(std::string s) {
        for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    }
};
