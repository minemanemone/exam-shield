#pragma once
// image.h — 흑백 float 영상과 BMP/GIF 저장기 (표준 라이브러리만 사용)
//
// 값의 범위는 쓰는 곳에 따라 다르다.
//   디스플레이 프레임: 0..1 (0 = 검정, 1 = 흰색)
//   카메라 사진:       0..255
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

class Image {
public:
    Image() = default;
    Image(int w, int h, float v = 0.0f) : w_(w), h_(h) {
        if (w < 0 || h < 0) throw std::invalid_argument("Image: 음수 크기");
        px_.assign(static_cast<size_t>(w) * static_cast<size_t>(h), v);
    }

    int width() const { return w_; }
    int height() const { return h_; }
    size_t size() const { return px_.size(); }
    bool empty() const { return px_.empty(); }

    float& at(int x, int y) { return px_[idx(x, y)]; }
    float at(int x, int y) const { return px_[idx(x, y)]; }
    float clampedAt(int x, int y) const {
        x = std::clamp(x, 0, w_ - 1);
        y = std::clamp(y, 0, h_ - 1);
        return px_[idx(x, y)];
    }
    float* row(int y) { return px_.data() + static_cast<size_t>(y) * w_; }
    const float* row(int y) const { return px_.data() + static_cast<size_t>(y) * w_; }
    float& operator[](size_t i) { return px_[i]; }
    float operator[](size_t i) const { return px_[i]; }

    Image& operator+=(const Image& o) {
        requireSameSize(o);
        for (size_t i = 0; i < px_.size(); ++i) px_[i] += o.px_[i];
        return *this;
    }
    Image& operator-=(const Image& o) {
        requireSameSize(o);
        for (size_t i = 0; i < px_.size(); ++i) px_[i] -= o.px_[i];
        return *this;
    }
    Image operator+(const Image& o) const { Image r(*this); r += o; return r; }
    Image operator-(const Image& o) const { Image r(*this); r -= o; return r; }
    Image& operator*=(float s) {
        for (float& v : px_) v *= s;
        return *this;
    }
    Image operator*(float s) const { Image r(*this); r *= s; return r; }

    // 원소별 곱
    Image mul(const Image& o) const {
        requireSameSize(o);
        Image r(*this);
        for (size_t i = 0; i < px_.size(); ++i) r.px_[i] *= o.px_[i];
        return r;
    }
    Image absolute() const {
        Image r(*this);
        for (float& v : r.px_) v = std::fabs(v);
        return r;
    }
    Image squared() const { return mul(*this); }

    // 3x3 이항 블러 ([1 2 1]/4 를 가로·세로로)
    Image blur3() const {
        Image tmp(w_, h_), out(w_, h_);
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x)
                tmp.at(x, y) = (clampedAt(x - 1, y) + 2.0f * at(x, y) + clampedAt(x + 1, y)) * 0.25f;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x)
                out.at(x, y) = (tmp.clampedAt(x, y - 1) + 2.0f * tmp.at(x, y) + tmp.clampedAt(x, y + 1)) * 0.25f;
        return out;
    }

    // (2r+1)x(2r+1) 상자 평균, 가장자리는 복제
    Image boxBlur(int r) const {
        if (r <= 0 || empty()) return *this;
        const float inv = 1.0f / static_cast<float>(2 * r + 1);
        Image tmp(w_, h_), out(w_, h_);
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                float s = 0;
                for (int d = -r; d <= r; ++d) s += clampedAt(x + d, y);
                tmp.at(x, y) = s * inv;
            }
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                float s = 0;
                for (int d = -r; d <= r; ++d) s += tmp.clampedAt(x, y + d);
                out.at(x, y) = s * inv;
            }
        return out;
    }

    // 최근접 확대 (f배)
    Image scaled(int f) const {
        if (f <= 1) return *this;
        Image r(w_ * f, h_ * f);
        for (int y = 0; y < r.h_; ++y)
            for (int x = 0; x < r.w_; ++x) r.at(x, y) = at(x / f, y / f);
        return r;
    }

    // f x f 평균 축소
    Image downscaled(int f) const {
        if (f <= 1) return *this;
        Image r(w_ / f, h_ / f);
        const float inv = 1.0f / static_cast<float>(f * f);
        for (int y = 0; y < r.h_; ++y)
            for (int x = 0; x < r.w_; ++x) {
                float s = 0;
                for (int dy = 0; dy < f; ++dy)
                    for (int dx = 0; dx < f; ++dx) s += at(x * f + dx, y * f + dy);
                r.at(x, y) = s * inv;
            }
        return r;
    }

    void clampValues(float lo, float hi) {
        for (float& v : px_) v = std::clamp(v, lo, hi);
    }

    double mean() const {
        if (px_.empty()) return 0.0;
        double s = 0;
        for (float v : px_) s += v;
        return s / static_cast<double>(px_.size());
    }
    double variance() const {
        if (px_.empty()) return 0.0;
        const double m = mean();
        double s = 0;
        for (float v : px_) s += (v - m) * (v - m);
        return s / static_cast<double>(px_.size());
    }
    double stddev() const { return std::sqrt(variance()); }

    static uint8_t toByte(float v, float lo, float hi) {
        const float t = (hi > lo) ? (v - lo) / (hi - lo) : 0.0f;
        return static_cast<uint8_t>(std::lround(std::clamp(t, 0.0f, 1.0f) * 255.0f));
    }

    // 24비트 BMP 저장. [lo, hi] 범위를 0..255로 펼친다.
    bool saveBMP(const std::string& path, float lo = 0.0f, float hi = 1.0f) const {
        std::ofstream o(path, std::ios::binary);
        if (!o) return false;
        const int rowBytes = (w_ * 3 + 3) & ~3;
        const uint32_t dataSize = static_cast<uint32_t>(rowBytes) * static_cast<uint32_t>(h_);
        o.put('B');
        o.put('M');
        putLE(o, 54 + dataSize, 4);
        putLE(o, 0, 4);
        putLE(o, 54, 4);
        putLE(o, 40, 4);
        putLE(o, static_cast<uint32_t>(w_), 4);
        putLE(o, static_cast<uint32_t>(h_), 4);
        putLE(o, 1, 2);
        putLE(o, 24, 2);
        putLE(o, 0, 4);
        putLE(o, dataSize, 4);
        putLE(o, 2835, 4);
        putLE(o, 2835, 4);
        putLE(o, 0, 4);
        putLE(o, 0, 4);
        std::vector<char> line(static_cast<size_t>(rowBytes), 0);
        for (int y = h_ - 1; y >= 0; --y) {
            for (int x = 0; x < w_; ++x) {
                const char g = static_cast<char>(toByte(at(x, y), lo, hi));
                line[static_cast<size_t>(x) * 3 + 0] = g;
                line[static_cast<size_t>(x) * 3 + 1] = g;
                line[static_cast<size_t>(x) * 3 + 2] = g;
            }
            o.write(line.data(), rowBytes);
        }
        return static_cast<bool>(o);
    }

    static void putLE(std::ostream& o, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) o.put(static_cast<char>((v >> (8 * i)) & 0xFF));
    }

private:
    int w_ = 0, h_ = 0;
    std::vector<float> px_;

    size_t idx(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x); }
    void requireSameSize(const Image& o) const {
        if (o.w_ != w_ || o.h_ != h_) throw std::invalid_argument("Image: 크기가 다름");
    }
};

// 움직이는 미리보기를 위한 최소 애니메이션 GIF 저장기 (256단계 흑백).
// 압축은 하지 않는다: 9비트 리터럴 코드만 쓰고 코드 표가 커지기 전에 clear 코드를 넣는다.
class GifWriter {
public:
    GifWriter(const std::string& path, int w, int h, int delayCentiseconds)
        : out_(path, std::ios::binary), w_(w), h_(h), delay_(delayCentiseconds) {
        if (!out_) return;
        out_.write("GIF89a", 6);
        Image::putLE(out_, static_cast<uint32_t>(w_), 2);
        Image::putLE(out_, static_cast<uint32_t>(h_), 2);
        out_.put(static_cast<char>(0xF7));  // 전역 팔레트 256색
        out_.put(0);
        out_.put(0);
        for (int i = 0; i < 256; ++i) {
            out_.put(static_cast<char>(i));
            out_.put(static_cast<char>(i));
            out_.put(static_cast<char>(i));
        }
        // 무한 반복 (NETSCAPE2.0)
        const unsigned char loop[] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 0x03, 0x01, 0x00, 0x00, 0x00};
        out_.write(reinterpret_cast<const char*>(loop), sizeof(loop));
    }
    GifWriter(const GifWriter&) = delete;
    GifWriter& operator=(const GifWriter&) = delete;
    ~GifWriter() { close(); }

    bool ok() const { return static_cast<bool>(out_); }

    void addFrame(const Image& img, float lo = 0.0f, float hi = 1.0f) {
        if (!out_ || img.width() != w_ || img.height() != h_) return;
        const unsigned char gce[] = {0x21, 0xF9, 0x04, 0x00,
                                     static_cast<unsigned char>(delay_ & 0xFF),
                                     static_cast<unsigned char>((delay_ >> 8) & 0xFF), 0x00, 0x00};
        out_.write(reinterpret_cast<const char*>(gce), sizeof(gce));
        out_.put(0x2C);
        Image::putLE(out_, 0, 2);
        Image::putLE(out_, 0, 2);
        Image::putLE(out_, static_cast<uint32_t>(w_), 2);
        Image::putLE(out_, static_cast<uint32_t>(h_), 2);
        out_.put(0);
        out_.put(8);  // LZW 최소 코드 크기

        std::vector<unsigned char> bytes;
        uint32_t acc = 0;
        int nbits = 0;
        auto emit = [&](uint32_t code) {
            acc |= code << nbits;
            nbits += 9;
            while (nbits >= 8) {
                bytes.push_back(static_cast<unsigned char>(acc & 0xFF));
                acc >>= 8;
                nbits -= 8;
            }
        };
        const uint32_t kClear = 256, kEnd = 257;
        emit(kClear);
        int sinceClear = 0;
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) {
                if (sinceClear == 250) {
                    emit(kClear);
                    sinceClear = 0;
                }
                emit(Image::toByte(img.at(x, y), lo, hi));
                ++sinceClear;
            }
        emit(kEnd);
        if (nbits > 0) bytes.push_back(static_cast<unsigned char>(acc & 0xFF));
        for (size_t i = 0; i < bytes.size(); i += 255) {
            const size_t n = std::min<size_t>(255, bytes.size() - i);
            out_.put(static_cast<char>(n));
            out_.write(reinterpret_cast<const char*>(bytes.data() + i), static_cast<std::streamsize>(n));
        }
        out_.put(0);
    }

    void close() {
        if (out_.is_open()) {
            out_.put(0x3B);
            out_.close();
        }
    }

private:
    std::ofstream out_;
    int w_, h_, delay_;
};
