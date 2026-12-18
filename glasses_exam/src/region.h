// region.h - 문제지에서 사람이 고른 영역(글자, 그림)을 보호 화면으로 바꾸는 엔진
// 입력: 영역을 잘라낸 흑백 그림 + 방법(1=프레임 교대, 2=움직이는 글자)
// 처리: 확대 -> 글자/그림 모양 추출 -> 가짜 모양 만들기 -> 보호 화면 만들기 -> AI 안경 촬영 시뮬레이션
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>
#include "alternate.h"
#include "camera.h"
#include "display.h"
#include "image.h"

struct RegionJob {
    int method = 2;  // 1 = 프레임 교대, 2 = 움직이는 글자
    int w = 0, h = 0;
    std::vector<uint8_t> gray;  // w*h, 0(검정)~255(흰색)
};

// 움직이는 글자(방법 2)의 설정: 점 크기, 속도(px/초), 점 진하기
struct MotionParams {
    int block = 8;        // 점 한 칸 (확대한 그림 기준 px): 크게 해야 사람이 움직임으로 읽기 쉬워요
    double speed = 120;   // 점이 흐르는 속도 (px/초)
    double tex = 0.50;    // 점 진하기
};

struct RegionResult {
    int method = 2, w = 0, h = 0;
    std::vector<std::vector<uint8_t>> frames;  // 보호 화면 프레임 (방법1: A, B / 방법2: 반복 재생용 여러 장)
    std::vector<uint8_t> human;                // 사람 눈이 보는 화면 (방법1: 두 장의 평균)
    std::vector<uint8_t> camera;               // AI 안경이 찍은 사진 한 장
};

class RegionProcessor {
public:
    static RegionResult process(const RegionJob& job, unsigned seed = 7, const MotionParams& mp = MotionParams()) {
        if (job.w < 4 || job.h < 4 || job.gray.size() != static_cast<size_t>(job.w) * job.h)
            throw std::invalid_argument("영역이 너무 작거나 데이터가 올바르지 않아요");
        Image src(job.w, job.h);
        for (size_t i = 0; i < src.size(); ++i) src[i] = job.gray[i];
        // 작은 영역은 2배 확대해서 점무늬가 글자 획보다 충분히 작게 만들어요
        if (static_cast<long>(job.w) * job.h * 4 <= 700000L) src = upscale2(src);
        Mask real = inkMask(src);
        real = dilate(real, 2);
        Mask fake = scramble(real, seed);

        RegionResult r;
        r.method = job.method;
        r.w = real.w;
        r.h = real.h;
        std::mt19937 rng(seed);
        CameraModel cam;
        if (job.method == 1) {
            AlternationConfig ac;  // 120Hz, 배경 160, 진하기 60, 타일 28
            AlternatingDisplay disp(real, fake, ac, seed);
            r.frames.push_back(toBytes(disp.frameA()));
            r.frames.push_back(toBytes(disp.frameB()));
            r.human = toBytes(disp.humanView());
            r.camera = toBytes(cam.capture(disp, 0.002, rng));
        } else {
            DisplayConfig dc;  // 움직임만(권장): 속도 40px/초, 점 진하기 0.30, 점 3px
            dc.mode = Protection::MotionOnly;
            dc.block = mp.block;
            dc.speed = mp.speed;
            dc.texAmp = mp.tex;
            dc.hz = 60;  // 화면에서 재생할 때의 주사율
            // 한 바퀴가 약 63프레임이 되도록 점무늬 반복 줄 수를 정해요
            const int texRows = std::max(4, static_cast<int>(std::lround(63.0 * dc.speed / (dc.hz * dc.block))));
            MotionDisplay play(real, fake, dc, seed, texRows);
            const int frames = static_cast<int>(std::lround(texRows * dc.block / dc.speed * dc.hz));  // 한 바퀴
            for (int k = 0; k < frames; ++k) r.frames.push_back(toBytes(play.frame(k)));
            r.human = r.frames[0];
            dc.hz = 120;  // AI 안경 촬영은 120Hz 화면 기준으로 시뮬레이션
            MotionDisplay shot(real, fake, dc, seed, texRows);
            r.camera = toBytes(cam.capture(shot, 0.002, rng));
        }
        return r;
    }

private:
    static std::vector<uint8_t> toBytes(const Image& im) {
        std::vector<uint8_t> v(im.size());
        for (size_t i = 0; i < v.size(); ++i) v[i] = static_cast<uint8_t>(std::min(255.f, std::max(0.f, im[i])) + 0.5f);
        return v;
    }
    static Image upscale2(const Image& s) {
        Image o(s.width() * 2, s.height() * 2);
        for (int y = 0; y < o.height(); ++y)
            for (int x = 0; x < o.width(); ++x) {
                const float fx = (x + 0.5f) / 2 - 0.5f, fy = (y + 0.5f) / 2 - 0.5f;
                const int x0 = std::max(0, static_cast<int>(std::floor(fx))), y0 = std::max(0, static_cast<int>(std::floor(fy)));
                const int x1 = std::min(s.width() - 1, x0 + 1), y1 = std::min(s.height() - 1, y0 + 1);
                const float ax = std::max(0.f, fx - x0), ay = std::max(0.f, fy - y0);
                o.at(x, y) = (s.at(x0, y0) * (1 - ax) + s.at(x1, y0) * ax) * (1 - ay) + (s.at(x0, y1) * (1 - ax) + s.at(x1, y1) * ax) * ay;
            }
        return o;
    }
    // 오츠(Otsu) 방법으로 글자(어두운 부분)와 배경을 가르는 기준 밝기를 찾아요
    static int otsu(const Image& im) {
        long hist[256] = {0};
        for (size_t i = 0; i < im.size(); ++i) hist[std::min(255, std::max(0, static_cast<int>(im[i])))]++;
        const double total = static_cast<double>(im.size());
        double sum = 0;
        for (int t = 0; t < 256; ++t) sum += t * static_cast<double>(hist[t]);
        double sumB = 0, wB = 0, best = -1;
        int thr = 128;
        for (int t = 0; t < 256; ++t) {
            wB += static_cast<double>(hist[t]);
            if (wB == 0) continue;
            const double wF = total - wB;
            if (wF == 0) break;
            sumB += t * static_cast<double>(hist[t]);
            const double mB = sumB / wB, mF = (sum - sumB) / wF;
            const double between = wB * wF * (mB - mF) * (mB - mF);
            if (between > best) { best = between; thr = t; }
        }
        return thr;
    }
    static Mask inkMask(const Image& im) {
        const int thr = otsu(im);
        Mask m;
        m.w = im.width();
        m.h = im.height();
        m.d.assign(im.size(), 0);
        size_t ink = 0;
        for (size_t i = 0; i < im.size(); ++i) { m.d[i] = im[i] <= thr ? 1 : 0; ink += m.d[i]; }
        if (ink > im.size() * 6 / 10)  // 어두운 배경에 밝은 글자인 경우: 뒤집기
            for (auto& v : m.d) v = v ? 0 : 1;
        return m;
    }
    // 글자를 조금 두껍게 (점무늬 몇 개 폭이 되도록)
    static Mask dilate(const Mask& m, int r) {
        Mask o = m;
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x) {
                if (m.at(x, y)) continue;
                bool hit = false;
                for (int dy = -r; dy <= r && !hit; ++dy)
                    for (int dx = -r; dx <= r; ++dx) {
                        const int xx = x + dx, yy = y + dy;
                        if (xx >= 0 && yy >= 0 && xx < m.w && yy < m.h && m.at(xx, yy)) { hit = true; break; }
                    }
                if (hit) o.d[static_cast<size_t>(y) * m.w + x] = 1;
            }
        return o;
    }
    // 가짜 모양: 같은 양의 잉크를 가진 다른 모양 (좌우 반전 + 조각 순서 섞기)
    static Mask scramble(const Mask& m, unsigned seed) {
        const int T = 16;
        const int tw = (m.w + T - 1) / T, th = (m.h + T - 1) / T;
        std::vector<int> order(static_cast<size_t>(tw) * th);
        for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
        std::mt19937 rng(seed * 31 + 5);
        std::shuffle(order.begin(), order.end(), rng);
        Mask o = m;
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x) {
                const int ti = (y / T) * tw + (x / T);
                const int src = order[static_cast<size_t>(ti)];
                int sx = (src % tw) * T + (x % T), sy = (src / tw) * T + (y % T);
                sx = std::min(m.w - 1, sx);
                sy = std::min(m.h - 1, sy);
                o.d[static_cast<size_t>(y) * m.w + x] = m.at(m.w - 1 - sx, sy);
            }
        return o;
    }
};
