#pragma once
#include <string>

#include "Image.h"

// 모든 방해 기법의 공통 인터페이스 (추상 클래스)
// 새 기법을 추가하려면 Filter를 상속해서 name()과 apply()만 구현하면 됨
class Filter {
public:
    virtual ~Filter() = default;

    virtual std::string name() const = 0;      // 메뉴/로그에 표시할 이름
    virtual std::string describe() const = 0;  // 현재 설정값 설명
    virtual void apply(Image& img) = 0;        // 이미지에 효과 적용
};
