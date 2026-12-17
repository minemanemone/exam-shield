#include "cbt/DecoySplitter.h"

#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

using cbt::gray;
using cbt::setGray;

DecoySplitter::DecoySplitter(int contrast, const std::string& decoyPath, bool tiles, int tileSize,
                             uint32_t seed)
    : FrameSplitter(contrast), decoyPath_(decoyPath), tiles_(tiles), tileSize_(tileSize),
      seed_(seed) {
    if (!decoySource_.load(decoyPath_))
        throw std::runtime_error("가짜 글 이미지를 열 수 없습니다: " + decoyPath_);
    if (tileSize_ < 1) throw std::invalid_argument("타일 크기는 1 이상이어야 합니다");
}

DecoySplitter::DecoySplitter(int contrast, const Image& decoySource, bool tiles, int tileSize,
                             uint32_t seed)
    : FrameSplitter(contrast), decoyPath_("(메모리)"), decoySource_(decoySource), tiles_(tiles),
      tileSize_(tileSize), seed_(seed) {
    if (decoySource_.empty()) throw std::invalid_argument("가짜 글 이미지가 비어 있습니다");
    if (tileSize_ < 1) throw std::invalid_argument("타일 크기는 1 이상이어야 합니다");
}

std::string DecoySplitter::describe() const {
    std::ostringstream os;
    os << decoyPath_ << ", 진하기 " << contrast() << ", 타일 섞기 "
       << (tiles_ ? "켬 (" + std::to_string(tileSize_) + "px)" : std::string("끔"));
    return os.str();
}

void DecoySplitter::fill(FramePair& out) const {
    const int w = out.real.width();
    const int h = out.real.height();
    out.decoy = cbt::toScreenLevels(decoySource_, contrast(), w, h);  // 진짜 글과 크기를 맞춤

    // 타일마다 "어느 장이 잔여분(2*진짜 - 가짜)을 떠안을지"를 무작위로 정함.
    // 안 섞으면 B장 한 장에 진짜 글이 통째로 모여서, 그 장이 찍히면 끝이다
    const int tilesX = (w + tileSize_ - 1) / tileSize_;
    const int tilesY = (h + tileSize_ - 1) / tileSize_;
    std::vector<char> flip(static_cast<size_t>(tilesX) * tilesY, 0);
    if (tiles_) {
        std::mt19937 rng(seed_);
        std::bernoulli_distribution coin(0.5);
        for (auto& f : flip) f = coin(rng) ? 1 : 0;
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int d = gray(out.decoy, x, y);
            const int resid = 2 * gray(out.real, x, y) - d;  // A가 d면 B는 이 값이어야 평균이 진짜
            const bool swapped = flip[static_cast<size_t>(y / tileSize_) * tilesX + x / tileSize_];
            setGray(out.a, x, y, swapped ? resid : d);
            setGray(out.b, x, y, swapped ? d : resid);
        }
    }
}
