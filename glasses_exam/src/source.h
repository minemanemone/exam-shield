// source.h - 화면(프레임 공급원)의 공통 인터페이스
// 움직임 글자(MotionDisplay)와 프레임 교대(AlternatingDisplay)가 이 인터페이스를 구현하고,
// 카메라 모델(CameraModel)은 어떤 화면이든 같은 방식으로 촬영한다. (다형성)
#pragma once

class FrameSource {
public:
    virtual ~FrameSource() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual double refreshHz() const = 0;                        // 화면 주사율
    virtual void rowAt(long k, int y, float* out) const = 0;     // k번째 새로고침의 y번째 줄
};
