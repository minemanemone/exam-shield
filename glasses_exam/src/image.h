// image.h - 그레이스케일 이미지 클래스 (BMP 저장 포함)
#pragma once
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

class Image {
public:
    Image(int w = 0, int h = 0, float v = 0.f) : w_(w), h_(h), p_(static_cast<size_t>(w) * h, v) {}

    int width() const { return w_; }
    int height() const { return h_; }
    float& at(int x, int y) { return p_[static_cast<size_t>(y) * w_ + x]; }
    float at(int x, int y) const { return p_[static_cast<size_t>(y) * w_ + x]; }
    float* row(int y) { return &p_[static_cast<size_t>(y) * w_]; }
    const float* row(int y) const { return &p_[static_cast<size_t>(y) * w_]; }
    size_t size() const { return p_.size(); }
    float operator[](size_t i) const { return p_[i]; }
    float& operator[](size_t i) { return p_[i]; }

    // 연산자 오버로딩: 이미지끼리 더하기/빼기, 상수 곱하기
    Image& operator+=(const Image& o) {
        for (size_t i = 0; i < p_.size(); ++i) p_[i] += o.p_[i];
        return *this;
    }
    Image operator-(const Image& o) const {
        Image r(*this);
        for (size_t i = 0; i < p_.size(); ++i) r.p_[i] -= o.p_[i];
        return r;
    }
    Image& operator*=(float s) {
        for (auto& v : p_) v *= s;
        return *this;
    }

    float mean() const {
        double s = 0;
        for (float v : p_) s += v;
        return p_.empty() ? 0.f : static_cast<float>(s / p_.size());
    }
    void clamp(float lo = 0.f, float hi = 255.f) {
        for (auto& v : p_) v = std::min(hi, std::max(lo, v));
    }

    // 3x3 평균 흐림
    Image blur3() const {
        Image r(w_, h_);
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                float s = 0;
                int n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w_ || yy >= h_) continue;
                        s += at(xx, yy);
                        ++n;
                    }
                r.at(x, y) = s / n;
            }
        return r;
    }

    // 확대해서 저장할 때 쓰는 단순 확대
    Image scaled(int f) const {
        Image r(w_ * f, h_ * f);
        for (int y = 0; y < r.h_; ++y)
            for (int x = 0; x < r.w_; ++x) r.at(x, y) = at(x / f, y / f);
        return r;
    }

    // 24비트 BMP로 저장 (어떤 뷰어에서든 열려요)
    bool saveBMP(const std::string& path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        const int rowBytes = (w_ * 3 + 3) & ~3;
        const uint32_t imgSize = static_cast<uint32_t>(rowBytes) * h_;
        const uint32_t fileSize = 54 + imgSize;
        uint8_t hd[54] = {'B', 'M'};
        auto put32 = [&](int off, uint32_t v) {
            for (int i = 0; i < 4; ++i) hd[off + i] = (v >> (8 * i)) & 0xFF;
        };
        put32(2, fileSize);
        put32(10, 54);
        put32(14, 40);
        put32(18, static_cast<uint32_t>(w_));
        put32(22, static_cast<uint32_t>(h_));
        hd[26] = 1;
        hd[28] = 24;
        put32(34, imgSize);
        f.write(reinterpret_cast<char*>(hd), 54);
        std::vector<uint8_t> line(rowBytes, 0);
        for (int y = h_ - 1; y >= 0; --y) {
            for (int x = 0; x < w_; ++x) {
                float v = std::min(255.f, std::max(0.f, at(x, y)));
                uint8_t b = static_cast<uint8_t>(v + 0.5f);
                line[x * 3] = line[x * 3 + 1] = line[x * 3 + 2] = b;
            }
            f.write(reinterpret_cast<char*>(line.data()), rowBytes);
        }
        return true;
    }

private:
    int w_, h_;
    std::vector<float> p_;
};
