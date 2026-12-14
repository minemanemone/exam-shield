#pragma once
// glyph.h — 5x7 비트맵 폰트(0-9, A-F)와 글자 마스크
#include <array>
#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace glyph {

constexpr int kW = 5;        // 글자 폭 (폰트 픽셀)
constexpr int kH = 7;        // 글자 높이
constexpr int kAdvance = 6;  // 글자 간격 포함 폭
constexpr int kDefaultMaxChars = 3;

using Rows = std::array<uint8_t, kH>;  // 한 줄 = 하위 5비트, 왼쪽이 비트 4

inline const Rows* rowsFor(char c) {
    static const Rows digits[10] = {
        Rows{0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110},  // 0
        Rows{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},  // 1
        Rows{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111},  // 2
        Rows{0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110},  // 3
        Rows{0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010},  // 4
        Rows{0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110},  // 5
        Rows{0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110},  // 6
        Rows{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000},  // 7
        Rows{0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110},  // 8
        Rows{0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100},  // 9
    };
    static const Rows hex[6] = {
        Rows{0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},  // A
        Rows{0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110},  // B
        Rows{0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110},  // C
        Rows{0b11100, 0b10010, 0b10001, 0b10001, 0b10001, 0b10010, 0b11100},  // D
        Rows{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111},  // E
        Rows{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000},  // F
    };
    if (c >= '0' && c <= '9') return &digits[c - '0'];
    if (c >= 'A' && c <= 'F') return &hex[c - 'A'];
    if (c >= 'a' && c <= 'f') return &hex[c - 'a'];
    return nullptr;
}

inline bool isProtectableChar(char c) { return rowsFor(c) != nullptr; }

// 앞뒤 공백 제거 + 대문자화
inline std::string normalize(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    std::string r = s.substr(b, e - b);
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

// 보호 가능한 값: 0-9, A-F 로만 된 1~maxChars 글자 (normalize 후 기준)
inline bool isProtectableValue(const std::string& raw, int maxChars = kDefaultMaxChars) {
    const std::string s = normalize(raw);
    if (s.empty() || static_cast<int>(s.size()) > maxChars) return false;
    for (char c : s)
        if (!isProtectableChar(c)) return false;
    return true;
}

inline int textWidth(int chars) { return chars > 0 ? kAdvance * chars - 1 : 0; }

}  // namespace glyph

// 이진 마스크 (1 = 글자 안쪽)
struct Mask {
    int w = 0, h = 0;
    std::vector<uint8_t> bits;

    Mask() = default;
    Mask(int w_, int h_) : w(w_), h(h_), bits(static_cast<size_t>(w_) * static_cast<size_t>(h_), 0) {}

    bool at(int x, int y) const {
        if (x < 0 || y < 0 || x >= w || y >= h) return false;
        return bits[static_cast<size_t>(y) * w + x] != 0;
    }
    void set(int x, int y, bool v) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        bits[static_cast<size_t>(y) * w + x] = v ? 1 : 0;
    }
    int count() const {
        int n = 0;
        for (uint8_t b : bits) n += b;
        return n;
    }
};

// 글자열을 scale배로 키운 딱 맞는 마스크: 크기 ((6n-1)*scale) x (7*scale)
inline Mask makeMask(const std::string& text, int scale, int maxChars = glyph::kDefaultMaxChars) {
    if (scale < 1) throw std::invalid_argument("makeMask: scale >= 1 이어야 함");
    const std::string s = glyph::normalize(text);
    if (!glyph::isProtectableValue(s, maxChars))
        throw std::invalid_argument("makeMask: 보호할 수 없는 값 '" + text + "' (0-9, A-F, 최대 " +
                                    std::to_string(maxChars) + "글자)");
    const int n = static_cast<int>(s.size());
    Mask m(glyph::textWidth(n) * scale, glyph::kH * scale);
    for (int i = 0; i < n; ++i) {
        const glyph::Rows& rows = *glyph::rowsFor(s[static_cast<size_t>(i)]);
        for (int fy = 0; fy < glyph::kH; ++fy)
            for (int fx = 0; fx < glyph::kW; ++fx) {
                if (!((rows[static_cast<size_t>(fy)] >> (glyph::kW - 1 - fx)) & 1)) continue;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx)
                        m.set((i * glyph::kAdvance + fx) * scale + dx, fy * scale + dy, true);
            }
    }
    return m;
}
