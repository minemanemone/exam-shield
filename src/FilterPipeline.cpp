#include "FilterPipeline.h"

void FilterPipeline::add(std::unique_ptr<Filter> filter) {
    if (filter) filters_.push_back(std::move(filter));
}

bool FilterPipeline::remove(size_t index) {
    if (index >= filters_.size()) return false;
    filters_.erase(filters_.begin() + static_cast<long>(index));
    return true;
}

void FilterPipeline::clear() { filters_.clear(); }

Image FilterPipeline::run(const Image& input) const {
    Image result = input;
    for (const auto& f : filters_) {
        f->apply(result);  // 가상 함수 호출 → 실제 필터 종류에 맞는 apply 실행
    }
    return result;
}
