// question.h - 문제 클래스 계층 (상속과 다형성)
#pragma once
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// 보호할 핵심 값: 정답에 필요한 실제 값과, 카메라에만 보이는 미끼 값
struct ProtectedKey {
    std::string real, fake;
    bool valid() const { return !real.empty(); }
};

class Question {
public:
    Question(std::string text, ProtectedKey key) : text_(std::move(text)), key_(std::move(key)) {}
    virtual ~Question() = default;

    virtual void print() const = 0;                         // 문제 출력
    virtual bool check(const std::string& answer) const = 0;  // 채점
    virtual std::string answerText() const = 0;             // 정답 표시

    const std::string& text() const { return text_; }
    const ProtectedKey& key() const { return key_; }

protected:
    std::string text_;
    ProtectedKey key_;
};

class MultipleChoice : public Question {
public:
    MultipleChoice(std::string text, std::vector<std::string> opts, int answer, ProtectedKey key)
        : Question(std::move(text), std::move(key)), opts_(std::move(opts)), answer_(answer) {
        if (answer_ < 1 || answer_ > static_cast<int>(opts_.size())) throw std::invalid_argument("정답 번호 오류");
    }
    void print() const override {
        std::cout << text_ << "\n";
        for (size_t i = 0; i < opts_.size(); ++i) std::cout << "  " << i + 1 << ") " << opts_[i] << "\n";
    }
    bool check(const std::string& a) const override { return a == std::to_string(answer_); }
    std::string answerText() const override { return std::to_string(answer_) + ") " + opts_[answer_ - 1]; }

private:
    std::vector<std::string> opts_;
    int answer_;
};

class ShortAnswer : public Question {
public:
    ShortAnswer(std::string text, std::string answer, ProtectedKey key)
        : Question(std::move(text), std::move(key)), answer_(std::move(answer)) {}
    void print() const override { std::cout << text_ << "\n  (단답형: 답을 직접 입력)\n"; }
    bool check(const std::string& a) const override { return a == answer_; }
    std::string answerText() const override { return answer_; }

private:
    std::string answer_;
};

// questions.txt 읽기
//   MC|문제|보기1;보기2;보기3;보기4|정답번호|실제값|미끼값
//   SA|문제|정답|실제값|미끼값      (실제값이 비면 보호 없음)
inline std::vector<std::string> splitBy(const std::string& s, char sep) {
    std::vector<std::string> v;
    std::string cur;
    std::istringstream ss(s);
    while (std::getline(ss, cur, sep)) v.push_back(cur);
    if (!s.empty() && s.back() == sep) v.push_back("");
    return v;
}

inline std::vector<std::unique_ptr<Question>> loadQuestions(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("문제 파일을 열 수 없어요: " + path);
    std::vector<std::unique_ptr<Question>> qs;
    std::string line;
    int lineNo = 0;
    while (std::getline(f, line)) {
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;
        auto p = splitBy(line, '|');
        try {
            if (p[0] == "MC" && p.size() >= 6) {
                qs.push_back(std::make_unique<MultipleChoice>(p[1], splitBy(p[2], ';'), std::stoi(p[3]),
                                                             ProtectedKey{p[4], p[5]}));
            } else if (p[0] == "SA" && p.size() >= 5) {
                qs.push_back(std::make_unique<ShortAnswer>(p[1], p[2], ProtectedKey{p[3], p[4]}));
            } else {
                throw std::runtime_error("형식 오류");
            }
        } catch (const std::exception& e) {
            std::cerr << "[경고] " << path << ":" << lineNo << " 줄을 건너뜀 (" << e.what() << ")\n";
        }
    }
    return qs;
}
