#pragma once
#include <cstdint>
#include <string>
#include <vector>

// RGB 이미지 (픽셀 하나당 R, G, B 3바이트)
// 좌표는 (x, y), 왼쪽 위가 (0, 0)
class Image {
public:
    Image() = default;
    Image(int width, int height, uint8_t fill = 255);

    bool load(const std::string& path);        // PNG, JPG, BMP 불러오기
    bool save(const std::string& path) const;  // PNG로 저장

    int width() const { return width_; }
    int height() const { return height_; }
    bool empty() const { return data_.empty(); }
    bool inBounds(int x, int y) const;

    // c: 0 = R, 1 = G, 2 = B
    uint8_t get(int x, int y, int c) const;
    void set(int x, int y, int c, uint8_t value);

    // 밝기(0~255). 흑백 변환이나 대비 계산에 사용
    double luminance(int x, int y) const;

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<uint8_t> data_;
};
