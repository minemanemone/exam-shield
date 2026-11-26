#pragma once
#include <memory>
#include <vector>

#include "Filter.h"

// 여러 필터를 순서대로 적용하는 관리 클래스
class FilterPipeline {
public:
    void add(std::unique_ptr<Filter> filter);
    bool remove(size_t index);
    void clear();

    size_t size() const { return filters_.size(); }
    const Filter& at(size_t index) const { return *filters_.at(index); }

    // 원본은 건드리지 않고, 필터를 모두 적용한 복사본을 반환
    Image run(const Image& input) const;

private:
    std::vector<std::unique_ptr<Filter>> filters_;
};
