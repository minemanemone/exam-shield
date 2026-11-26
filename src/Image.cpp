#include "Image.h"

#include <stdexcept>

#include "stb_image.h"
#include "stb_image_write.h"

Image::Image(int width, int height, uint8_t fill)
    : width_(width), height_(height),
      data_(static_cast<size_t>(width) * height * 3, fill) {}

bool Image::load(const std::string& path) {
    int w = 0, h = 0, channels = 0;
    // 원본 채널 수와 상관없이 RGB 3채널로 읽음
    unsigned char* pixels = stbi_load(path.c_str(), &w, &h, &channels, 3);
    if (!pixels) return false;

    width_ = w;
    height_ = h;
    data_.assign(pixels, pixels + static_cast<size_t>(w) * h * 3);
    stbi_image_free(pixels);
    return true;
}

bool Image::save(const std::string& path) const {
    if (empty()) return false;
    return stbi_write_png(path.c_str(), width_, height_, 3, data_.data(), width_ * 3) != 0;
}

bool Image::inBounds(int x, int y) const {
    return x >= 0 && y >= 0 && x < width_ && y < height_;
}

uint8_t Image::get(int x, int y, int c) const {
    if (!inBounds(x, y) || c < 0 || c > 2) throw std::out_of_range("Image::get 범위 초과");
    return data_[(static_cast<size_t>(y) * width_ + x) * 3 + c];
}

void Image::set(int x, int y, int c, uint8_t value) {
    if (!inBounds(x, y) || c < 0 || c > 2) throw std::out_of_range("Image::set 범위 초과");
    data_[(static_cast<size_t>(y) * width_ + x) * 3 + c] = value;
}

double Image::luminance(int x, int y) const {
    // ITU-R BT.601 가중치
    return 0.299 * get(x, y, 0) + 0.587 * get(x, y, 1) + 0.114 * get(x, y, 2);
}
