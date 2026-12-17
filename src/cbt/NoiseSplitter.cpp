#include "cbt/NoiseSplitter.h"

#include <algorithm>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

using cbt::gray;
using cbt::setGray;

NoiseSplitter::NoiseSplitter(int contrast, int blockSize, uint32_t seed)
    : FrameSplitter(contrast), blockSize_(blockSize), seed_(seed) {
    if (blockSize_ < 1) throw std::invalid_argument("알갱이 크기는 1 이상이어야 합니다");
}

std::string NoiseSplitter::describe() const {
    std::ostringstream os;
    os << "진하기 " << contrast() << ", 알갱이 " << blockSize_ << "px";
    return os.str();
}

void NoiseSplitter::fill(FramePair& out) const {
    const int w = out.real.width();
    const int h = out.real.height();

    // 노이즈 세기는 진하기만큼. 단 배경 + 노이즈가 255를 넘지 않게 제한
    const int amp = std::min(contrast(), 255 - cbt::kBackground);
    const int blocksX = (w + blockSize_ - 1) / blockSize_;
    const int blocksY = (h + blockSize_ - 1) / blockSize_;

    std::mt19937 rng(seed_);
    std::uniform_int_distribution<int> dist(-amp, amp);
    std::vector<int> noise(static_cast<size_t>(blocksX) * blocksY);
    for (auto& q : noise) q = dist(rng);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int v = gray(out.real, x, y);
            const int q = noise[static_cast<size_t>(y / blockSize_) * blocksX + x / blockSize_];
            setGray(out.a, x, y, v + q);
            setGray(out.b, x, y, v - q);
        }
    }
}
