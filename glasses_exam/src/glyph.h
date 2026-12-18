// glyph.h - 5x7 비트맵 글꼴(숫자 0~9, 영문 A~F)과 글자 마스크 만들기
#pragma once
#include <array>
#include <stdexcept>
#include <string>
#include <vector>

struct Mask {
    int w = 0, h = 0;
    std::vector<uint8_t> d;  // 1이면 글자 안쪽
    uint8_t at(int x, int y) const { return d[static_cast<size_t>(y) * w + x]; }
};

class GlyphFont {
public:
    static const int kCols = 5, kRows = 7;

    static const std::array<const char*, 7>& get(char c) {
        static const std::array<const char*, 7> G[] = {
            {"01110", "10001", "10011", "10101", "11001", "10001", "01110"},  // 0
            {"00100", "01100", "00100", "00100", "00100", "00100", "01110"},  // 1
            {"01110", "10001", "00001", "00010", "00100", "01000", "11111"},  // 2
            {"11110", "00001", "00001", "01110", "00001", "00001", "11110"},  // 3
            {"00010", "00110", "01010", "10010", "11111", "00010", "00010"},  // 4
            {"11111", "10000", "11110", "00001", "00001", "10001", "01110"},  // 5
            {"00110", "01000", "10000", "11110", "10001", "10001", "01110"},  // 6
            {"11111", "00001", "00010", "00100", "01000", "01000", "01000"},  // 7
            {"01110", "10001", "10001", "01110", "10001", "10001", "01110"},  // 8
            {"01110", "10001", "10001", "01111", "00001", "00010", "01100"},  // 9
            {"01110", "10001", "10001", "11111", "10001", "10001", "10001"},  // A
            {"11110", "10001", "10001", "11110", "10001", "10001", "11110"},  // B
            {"01110", "10001", "10000", "10000", "10000", "10001", "01110"},  // C
            {"11110", "10001", "10001", "10001", "10001", "10001", "11110"},  // D
            {"11111", "10000", "10000", "11110", "10000", "10000", "11111"},  // E
            {"11111", "10000", "10000", "11110", "10000", "10000", "10000"},  // F
        };
        if (c >= '0' && c <= '9') return G[c - '0'];
        if (c >= 'A' && c <= 'F') return G[10 + (c - 'A')];
        if (c >= 'a' && c <= 'f') return G[10 + (c - 'a')];
        throw std::invalid_argument(std::string("지원하지 않는 글자: ") + c);
    }

    // 캔버스 크기는 최대 maxChars 글자, 한 칸 크기 scale(px)로 고정해서 모든 값이 같은 크기가 돼요.
    static Mask makeMask(const std::string& text, int scale, int maxChars) {
        if (static_cast<int>(text.size()) > maxChars) throw std::invalid_argument("값이 너무 길어요: " + text);
        Mask m;
        m.w = (maxChars * (kCols + 1) - 1 + 2) * scale;
        m.h = (kRows + 2) * scale;
        m.d.assign(static_cast<size_t>(m.w) * m.h, 0);
        const int textW = (static_cast<int>(text.size()) * (kCols + 1) - 1) * scale;
        const int x0 = (m.w - textW) / 2, y0 = scale;
        for (size_t ci = 0; ci < text.size(); ++ci) {
            const auto& g = get(text[ci]);
            for (int r = 0; r < kRows; ++r)
                for (int c = 0; c < kCols; ++c) {
                    if (g[r][c] != '1') continue;
                    for (int dy = 0; dy < scale; ++dy)
                        for (int dx = 0; dx < scale; ++dx) {
                            int x = x0 + (static_cast<int>(ci) * (kCols + 1) + c) * scale + dx;
                            int y = y0 + r * scale + dy;
                            m.d[static_cast<size_t>(y) * m.w + x] = 1;
                        }
                }
        }
        return m;
    }
};
