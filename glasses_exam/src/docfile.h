// docfile.h - 문제지 파일(PDF, Word .docx, 텍스트)에서 글을 뽑아내는 읽기 엔진
// 표준 라이브러리만 사용해요. 압축(deflate)을 푸는 코드와 zip, PDF 구조 해석을 직접 구현했어요.
#pragma once
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace doc {

using Bytes = std::vector<unsigned char>;

inline Bytes readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("파일을 열 수 없어요: " + path);
    return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// ---------------------------------------------------------------- deflate 해제 (RFC 1951)
class Inflater {
public:
    Inflater(const unsigned char* p, size_t n) : p_(p), n_(n) {}
    Bytes run() {
        bool last = false;
        while (!last) {
            last = bits(1);
            const int type = bits(2);
            if (type == 0) stored();
            else if (type == 1) { fixedTables(); block(); }
            else if (type == 2) { dynamicTables(); block(); }
            else throw std::runtime_error("압축 데이터가 올바르지 않아요");
        }
        return out_;
    }

private:
    struct Huff {
        std::vector<int> count, symbol;
        void build(const std::vector<int>& len) {
            count.assign(16, 0);
            symbol.assign(len.size(), 0);
            for (int l : len) count[l]++;
            count[0] = 0;
            std::vector<int> offs(16, 0);
            for (int i = 1; i < 16; i++) offs[i] = offs[i - 1] + count[i - 1];
            for (size_t s = 0; s < len.size(); s++)
                if (len[s]) symbol[offs[len[s]]++] = static_cast<int>(s);
        }
    };
    const unsigned char* p_;
    size_t n_, pos_ = 0;
    uint32_t bitbuf_ = 0;
    int bitcnt_ = 0;
    Bytes out_;
    Huff lit_, dist_;

    int bits(int need) {
        long val = bitbuf_;
        while (bitcnt_ < need) {
            if (pos_ >= n_) throw std::runtime_error("압축 데이터가 중간에 끝났어요");
            val |= static_cast<long>(p_[pos_++]) << bitcnt_;
            bitcnt_ += 8;
        }
        bitbuf_ = static_cast<uint32_t>(val >> need);
        bitcnt_ -= need;
        return static_cast<int>(val & ((1L << need) - 1));
    }
    int decode(const Huff& h) {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; len++) {
            code |= bits(1);
            const int count = h.count[len];
            if (code - count < first) return h.symbol[index + (code - first)];
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
        }
        throw std::runtime_error("압축 부호를 해석하지 못했어요");
    }
    void stored() {
        bitbuf_ = 0;
        bitcnt_ = 0;
        if (pos_ + 4 > n_) throw std::runtime_error("압축 데이터가 중간에 끝났어요");
        const unsigned len = p_[pos_] | (p_[pos_ + 1] << 8);
        pos_ += 4;
        if (pos_ + len > n_) throw std::runtime_error("압축 데이터가 중간에 끝났어요");
        out_.insert(out_.end(), p_ + pos_, p_ + pos_ + len);
        pos_ += len;
    }
    void fixedTables() {
        std::vector<int> l(288);
        for (int i = 0; i < 144; i++) l[i] = 8;
        for (int i = 144; i < 256; i++) l[i] = 9;
        for (int i = 256; i < 280; i++) l[i] = 7;
        for (int i = 280; i < 288; i++) l[i] = 8;
        lit_.build(l);
        dist_.build(std::vector<int>(30, 5));
    }
    void dynamicTables() {
        const int nlen = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
        static const int order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        std::vector<int> lengths(19, 0);
        for (int i = 0; i < ncode; i++) lengths[order[i]] = bits(3);
        Huff lencode;
        lencode.build(lengths);
        std::vector<int> all(nlen + ndist, 0);
        int idx = 0;
        while (idx < nlen + ndist) {
            int sym = decode(lencode);
            if (sym < 16) all[idx++] = sym;
            else {
                int len = 0, rep;
                if (sym == 16) {
                    if (idx == 0) throw std::runtime_error("압축 표가 올바르지 않아요");
                    len = all[idx - 1];
                    rep = 3 + bits(2);
                } else if (sym == 17) rep = 3 + bits(3);
                else rep = 11 + bits(7);
                if (idx + rep > nlen + ndist) throw std::runtime_error("압축 표가 올바르지 않아요");
                while (rep--) all[idx++] = len;
            }
        }
        lit_.build(std::vector<int>(all.begin(), all.begin() + nlen));
        dist_.build(std::vector<int>(all.begin() + nlen, all.end()));
    }
    void block() {
        static const int lbase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const int lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static const int dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        static const int dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        while (true) {
            int sym = decode(lit_);
            if (sym < 256) out_.push_back(static_cast<unsigned char>(sym));
            else if (sym == 256) return;
            else {
                sym -= 257;
                if (sym >= 29) throw std::runtime_error("압축 데이터가 올바르지 않아요");
                const int len = lbase[sym] + bits(lext[sym]);
                const int ds = decode(dist_);
                if (ds >= 30) throw std::runtime_error("압축 데이터가 올바르지 않아요");
                const size_t dist = static_cast<size_t>(dbase[ds] + bits(dext[ds]));
                if (dist > out_.size()) throw std::runtime_error("압축 데이터가 올바르지 않아요");
                for (int i = 0; i < len; i++) out_.push_back(out_[out_.size() - dist]);
            }
        }
    }
};

inline Bytes inflateRaw(const unsigned char* p, size_t n) { return Inflater(p, n).run(); }
inline Bytes inflateZlib(const Bytes& b) {
    if (b.size() < 3) return {};
    return inflateRaw(b.data() + 2, b.size() - 2);  // 앞 2바이트는 zlib 머리말
}

// ---------------------------------------------------------------- 글자 인코딩 도우미
inline void appendUtf8(std::string& s, uint32_t c) {
    if (c < 0x80) s += static_cast<char>(c);
    else if (c < 0x800) { s += static_cast<char>(0xC0 | (c >> 6)); s += static_cast<char>(0x80 | (c & 0x3F)); }
    else if (c < 0x10000) { s += static_cast<char>(0xE0 | (c >> 12)); s += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); s += static_cast<char>(0x80 | (c & 0x3F)); }
    else { s += static_cast<char>(0xF0 | (c >> 18)); s += static_cast<char>(0x80 | ((c >> 12) & 0x3F)); s += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); s += static_cast<char>(0x80 | (c & 0x3F)); }
}

// ---------------------------------------------------------------- Word (.docx)
inline uint32_t le32(const Bytes& b, size_t o) { return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (static_cast<uint32_t>(b[o + 3]) << 24); }
inline uint32_t le16(const Bytes& b, size_t o) { return b[o] | (b[o + 1] << 8); }

inline std::string zipEntry(const Bytes& z, const std::string& name) {
    if (z.size() < 22) throw std::runtime_error("zip 파일이 아니에요");
    size_t e = z.size() - 22;
    while (e > 0 && le32(z, e) != 0x06054b50) e--;
    if (le32(z, e) != 0x06054b50) throw std::runtime_error("zip 파일이 아니에요");
    size_t p = le32(z, e + 16);
    const unsigned n = le16(z, e + 10);
    for (unsigned i = 0; i < n && p + 46 <= z.size(); i++) {
        const unsigned method = le16(z, p + 10), csize = le32(z, p + 20), nl = le16(z, p + 28), xl = le16(z, p + 30), cl = le16(z, p + 32), off = le32(z, p + 42);
        const std::string nm(z.begin() + p + 46, z.begin() + p + 46 + nl);
        p += 46 + nl + xl + cl;
        if (nm != name) continue;
        const size_t st = off + 30 + le16(z, off + 26) + le16(z, off + 28);
        if (st + csize > z.size()) throw std::runtime_error("zip 파일이 손상됐어요");
        if (method == 0) return std::string(z.begin() + st, z.begin() + st + csize);
        if (method != 8) throw std::runtime_error("지원하지 않는 압축 방식이에요");
        Bytes o = inflateRaw(z.data() + st, csize);
        return std::string(o.begin(), o.end());
    }
    throw std::runtime_error("docx 안에 " + name + " 이(가) 없어요");
}

inline std::string xmlDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '&') {
            const size_t e = s.find(';', i);
            if (e != std::string::npos && e - i <= 8) {
                const std::string t = s.substr(i + 1, e - i - 1);
                if (t == "amp") { o += '&'; i = e; continue; }
                if (t == "lt") { o += '<'; i = e; continue; }
                if (t == "gt") { o += '>'; i = e; continue; }
                if (t == "quot") { o += '"'; i = e; continue; }
                if (t == "apos") { o += '\''; i = e; continue; }
                if (!t.empty() && t[0] == '#') {
                    const uint32_t c = t[1] == 'x' ? std::stoul(t.substr(2), nullptr, 16) : std::stoul(t.substr(1));
                    appendUtf8(o, c);
                    i = e;
                    continue;
                }
            }
        }
        o += s[i];
    }
    return o;
}

inline std::string readDocx(const std::string& path) {
    const std::string xml = zipEntry(readFile(path), "word/document.xml");
    std::string out;
    size_t i = 0;
    while (i < xml.size()) {
        if (xml[i] != '<') { i++; continue; }
        const size_t e = xml.find('>', i);
        if (e == std::string::npos) break;
        const std::string tag = xml.substr(i + 1, e - i - 1);
        if (tag.rfind("w:t", 0) == 0 && (tag.size() == 3 || tag[3] == ' ') && tag.back() != '/') {
            const size_t close = xml.find("</w:t>", e);
            if (close == std::string::npos) break;
            out += xmlDecode(xml.substr(e + 1, close - e - 1));
            i = close + 6;
            continue;
        }
        if (tag == "/w:p") out += '\n';
        else if (tag.rfind("w:br", 0) == 0) out += '\n';
        else if (tag.rfind("w:tab", 0) == 0) out += '\t';
        i = e + 1;
    }
    return out;
}

// ---------------------------------------------------------------- PDF
class PdfReader {
public:
    explicit PdfReader(const std::string& path) : data_(readFile(path)) {
        if (data_.size() < 8 || std::string(data_.begin(), data_.begin() + 5) != "%PDF-") throw std::runtime_error("PDF 파일이 아니에요");
        scanObjects();
    }

    std::string text() {
        buildFonts();
        std::string out;
        for (int pg : pageObjects()) {
            std::map<std::string, int> fontOf = pageFonts(pg);
            for (int cs : contentsOf(pg)) {
                auto it = objs_.find(cs);
                if (it == objs_.end()) continue;
                out += extract(streamOf(it->second), fontOf);
            }
            if (!out.empty() && out.back() != '\n') out += '\n';
        }
        if (out.find_first_not_of(" \n\t") == std::string::npos)
            throw std::runtime_error("글자를 찾지 못했어요 (스캔 이미지 PDF이거나 지원하지 않는 형식일 수 있어요)");
        return out;
    }

private:
    struct Obj { std::string dict; Bytes stream; bool hasStream = false; };
    struct CMap { std::map<uint32_t, std::string> m; int bytes = 2; };
    Bytes data_;
    std::map<int, Obj> objs_;
    std::map<int, CMap> cmaps_;  // 글꼴 객체 번호 -> 글자 대응표

    static bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }
    static bool isWs(unsigned char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || c == 0; }

    static std::string streamOf(const Obj& o) { return std::string(o.stream.begin(), o.stream.end()); }

    void scanObjects() {
        const std::string s(data_.begin(), data_.end());
        size_t pos = 0;
        while ((pos = s.find(" obj", pos)) != std::string::npos) {
            // 앞쪽의 "번호 세대" 읽기
            size_t a = pos;
            while (a > 0 && isDigit(s[a - 1])) a--;
            if (a == pos || a == 0 || !isWs(s[a - 1])) { pos += 4; continue; }
            size_t b = a - 1;
            while (b > 0 && isWs(s[b - 1])) b--;
            size_t c = b;
            while (c > 0 && isDigit(s[c - 1])) c--;
            if (c == b) { pos += 4; continue; }
            const int num = std::atoi(s.substr(c, b - c).c_str());
            const size_t bodyStart = pos + 4;
            const size_t end = s.find("endobj", bodyStart);
            if (end == std::string::npos) break;
            Obj o;
            std::string body = s.substr(bodyStart, end - bodyStart);
            const size_t sp = body.find("stream");
            if (sp != std::string::npos && body.find("endstream") != std::string::npos) {
                o.dict = body.substr(0, sp);
                size_t st = sp + 6;
                if (st < body.size() && body[st] == '\r') st++;
                if (st < body.size() && body[st] == '\n') st++;
                size_t en = body.rfind("endstream");
                while (en > st && (body[en - 1] == '\n' || body[en - 1] == '\r')) en--;
                Bytes raw(body.begin() + st, body.begin() + en);
                o.hasStream = true;
                if (o.dict.find("/FlateDecode") != std::string::npos) {
                    try { raw = inflateZlib(raw); } catch (...) { raw.clear(); }
                }
                o.stream = std::move(raw);
            } else o.dict = body;
            objs_[num] = o;
            if (o.dict.find("/ObjStm") != std::string::npos) unpackObjStm(o);
            pos = end + 6;
        }
    }
    void unpackObjStm(const Obj& o) {
        const int n = intAfter(o.dict, "/N"), first = intAfter(o.dict, "/First");
        const std::string s = streamOf(o);
        std::istringstream hs(s.substr(0, std::min<size_t>(first, s.size())));
        std::vector<std::pair<int, int>> v;
        for (int i = 0; i < n; i++) { int num, off; if (!(hs >> num >> off)) break; v.push_back({num, off}); }
        for (size_t i = 0; i < v.size(); i++) {
            const size_t a = first + v[i].second, b = i + 1 < v.size() ? first + v[i + 1].second : s.size();
            if (a <= s.size()) { Obj x; x.dict = s.substr(a, std::min(b, s.size()) - a); objs_[v[i].first] = x; }
        }
    }
    static int intAfter(const std::string& d, const std::string& key) {
        size_t p = d.find(key);
        while (p != std::string::npos && p + key.size() < d.size() && std::isalpha(static_cast<unsigned char>(d[p + key.size()]))) p = d.find(key, p + 1);
        if (p == std::string::npos) return 0;
        return std::atoi(d.c_str() + p + key.size());
    }
    // "/Key 12 0 R" 에서 12 를 꺼냄 (없으면 -1)
    static int refAfter(const std::string& d, const std::string& key) {
        size_t p = d.find(key);
        while (p != std::string::npos && p + key.size() < d.size() && std::isalnum(static_cast<unsigned char>(d[p + key.size()]))) p = d.find(key, p + 1);
        if (p == std::string::npos) return -1;
        std::istringstream is(d.substr(p + key.size(), 40));
        int n, g; char r;
        if (is >> n >> g >> r && r == 'R') return n;
        return -1;
    }

    void buildFonts() {
        for (auto& kv : objs_) {
            const int cm = kv.second.dict.find("/ToUnicode") != std::string::npos ? refAfter(kv.second.dict, "/ToUnicode") : -1;
            if (cm < 0 || !objs_.count(cm)) continue;
            cmaps_[kv.first] = parseCMap(streamOf(objs_[cm]));
        }
    }
    static uint32_t hexVal(const std::string& h) { return h.empty() ? 0 : static_cast<uint32_t>(std::stoul(h, nullptr, 16)); }
    static std::string utf16hex(const std::string& h) {
        std::string o;
        for (size_t i = 0; i + 4 <= h.size(); i += 4) {
            uint32_t u = hexVal(h.substr(i, 4));
            if (u >= 0xD800 && u < 0xDC00 && i + 8 <= h.size()) {
                const uint32_t lo = hexVal(h.substr(i + 4, 4));
                u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                i += 4;
            }
            appendUtf8(o, u);
        }
        return o;
    }
    static std::vector<std::string> hexTokens(const std::string& line) {
        std::vector<std::string> v;
        size_t i = 0;
        while ((i = line.find('<', i)) != std::string::npos) {
            const size_t e = line.find('>', i);
            if (e == std::string::npos) break;
            std::string h;
            for (size_t k = i + 1; k < e; k++) if (!isWs(line[k])) h += line[k];
            v.push_back(h);
            i = e + 1;
        }
        return v;
    }
    static CMap parseCMap(const std::string& s) {
        CMap cm;
        size_t p = s.find("begincodespacerange");
        if (p != std::string::npos) {
            const auto t = hexTokens(s.substr(p, s.find("endcodespacerange", p) - p));
            if (!t.empty()) cm.bytes = static_cast<int>(t[0].size() / 2);
        }
        size_t i = 0;
        while ((i = s.find("beginbfchar", i)) != std::string::npos) {
            const size_t e = s.find("endbfchar", i);
            const auto t = hexTokens(s.substr(i + 11, e - i - 11));
            for (size_t k = 0; k + 1 < t.size(); k += 2) cm.m[hexVal(t[k])] = utf16hex(t[k + 1]);
            i = e;
        }
        i = 0;
        while ((i = s.find("beginbfrange", i)) != std::string::npos) {
            const size_t e = s.find("endbfrange", i);
            std::istringstream ls(s.substr(i + 12, e - i - 12));
            std::string line;
            while (std::getline(ls, line)) {
                const size_t br = line.find('[');
                if (br != std::string::npos) {  // <lo> <hi> [<a> <b> ...]
                    const auto t = hexTokens(line);
                    if (t.size() >= 3) {
                        uint32_t lo = hexVal(t[0]);
                        for (size_t k = 2; k < t.size(); k++) cm.m[lo + static_cast<uint32_t>(k - 2)] = utf16hex(t[k]);
                    }
                    continue;
                }
                const auto t = hexTokens(line);
                if (t.size() < 3) continue;
                const uint32_t lo = hexVal(t[0]), hi = hexVal(t[1]);
                uint32_t base = 0;
                const std::string& d = t[2];
                if (d.size() <= 4) base = hexVal(d);
                else base = hexVal(d.substr(0, 4));
                for (uint32_t c = lo; c <= hi && c - lo < 70000; c++) {
                    std::string o;
                    appendUtf8(o, base + (c - lo));
                    cm.m[c] = o;
                }
            }
            i = e;
        }
        return cm;
    }

    std::vector<int> pageObjects() {
        std::vector<int> v;
        for (auto& kv : objs_) {
            const std::string& d = kv.second.dict;
            const size_t t = d.find("/Type");
            if (t == std::string::npos) continue;
            size_t k = t + 5;
            while (k < d.size() && isWs(d[k])) k++;
            if (d.compare(k, 5, "/Page") == 0 && !(k + 5 < d.size() && d[k + 5] == 's')) v.push_back(kv.first);
        }
        return v;  // 객체 번호 순서
    }
    std::vector<int> contentsOf(int pg) {
        std::vector<int> v;
        const std::string& d = objs_[pg].dict;
        const size_t p = d.find("/Contents");
        if (p == std::string::npos) return v;
        size_t k = p + 9;
        while (k < d.size() && isWs(d[k])) k++;
        if (k < d.size() && d[k] == '[') {
            std::istringstream is(d.substr(k + 1, d.find(']', k) - k - 1));
            int n, g; char r;
            while (is >> n >> g >> r) v.push_back(n);
        } else {
            const int r = refAfter(d, "/Contents");
            if (r >= 0) {
                const std::string& cd = objs_.count(r) ? objs_[r].dict : std::string();
                if (objs_.count(r) && !objs_[r].hasStream && cd.find('[') != std::string::npos) {
                    std::istringstream is(cd.substr(cd.find('[') + 1));
                    int n, g; char rr;
                    while (is >> n >> g >> rr) v.push_back(n);
                } else v.push_back(r);
            }
        }
        return v;
    }
    // 어떤 객체의 사전 글에서 key 뒤의 << ... >> 를 꺼냄 (참조면 그 객체의 사전)
    std::string dictAfter(const std::string& d, const std::string& key) {
        const size_t p = d.find(key);
        if (p == std::string::npos) return "";
        size_t k = p + key.size();
        while (k < d.size() && isWs(d[k])) k++;
        if (d.compare(k, 2, "<<") == 0) {
            int depth = 0; size_t i = k;
            for (; i + 1 < d.size(); i++) {
                if (d.compare(i, 2, "<<") == 0) { depth++; i++; }
                else if (d.compare(i, 2, ">>") == 0) { depth--; i++; if (depth == 0) { i++; break; } }
            }
            return d.substr(k, i - k);
        }
        const int r = refAfter(d, key);
        return r >= 0 && objs_.count(r) ? objs_[r].dict : "";
    }
    std::map<std::string, int> pageFonts(int pg) {
        std::string res = dictAfter(objs_[pg].dict, "/Resources");
        if (res.empty()) {  // 부모 쪽에 있는 경우
            const int par = refAfter(objs_[pg].dict, "/Parent");
            if (par >= 0 && objs_.count(par)) res = dictAfter(objs_[par].dict, "/Resources");
        }
        const std::string fd = dictAfter(res, "/Font");
        std::map<std::string, int> m;
        size_t i = 0;
        while ((i = fd.find('/', i)) != std::string::npos) {
            size_t e = i + 1;
            while (e < fd.size() && !isWs(fd[e]) && fd[e] != '/' && fd[e] != '<' && fd[e] != '[') e++;
            const std::string name = fd.substr(i + 1, e - i - 1);
            std::istringstream is(fd.substr(e, 30));
            int n, g; char r;
            if (is >> n >> g >> r && r == 'R') m[name] = n;
            i = e;
        }
        return m;
    }

    // 화면 만들기 명령(Tj, TJ, Td, Tm ...)을 읽어 글자를 모은다
    std::string extract(const std::string& cs, const std::map<std::string, int>& fonts) {
        std::string out, line;
        const CMap* cur = nullptr;
        double y = 0;
        bool haveY = false;
        std::vector<std::string> ops;  // 피연산자 (문자열/숫자/이름)
        std::vector<std::string> strs;
        auto flush = [&]() { if (!line.empty()) { out += line + "\n"; line.clear(); } };
        auto moveY = [&](double ny) {
            if (haveY && std::abs(ny - y) > 2.0) flush();
            y = ny;
            haveY = true;
        };
        auto decode = [&](const std::string& raw) {
            if (!cur) { for (unsigned char c : raw) if (c >= 32 && c < 127) line += static_cast<char>(c); return; }
            const int w = cur->bytes;
            for (size_t i = 0; i + w <= raw.size(); i += w) {
                uint32_t code = 0;
                for (int k = 0; k < w; k++) code = (code << 8) | static_cast<unsigned char>(raw[i + k]);
                auto it = cur->m.find(code);
                if (it != cur->m.end()) line += it->second;
            }
        };
        size_t i = 0;
        const size_t n = cs.size();
        while (i < n) {
            const char c = cs[i];
            if (isWs(c)) { i++; continue; }
            if (c == '(') {  // 문자열
                std::string s; int depth = 1; i++;
                while (i < n && depth > 0) {
                    char ch = cs[i++];
                    if (ch == '\\' && i < n) {
                        const char e = cs[i++];
                        if (e == 'n') s += '\n'; else if (e == 'r') s += '\r'; else if (e == 't') s += '\t';
                        else if (e >= '0' && e <= '7') { int v = e - '0'; for (int k = 0; k < 2 && i < n && cs[i] >= '0' && cs[i] <= '7'; k++) v = v * 8 + (cs[i++] - '0'); s += static_cast<char>(v); }
                        else if (e != '\n') s += e;
                    } else if (ch == '(') { depth++; s += ch; }
                    else if (ch == ')') { if (--depth > 0) s += ch; }
                    else s += ch;
                }
                strs.push_back(s); ops.push_back("S"); continue;
            }
            if (c == '<' && i + 1 < n && cs[i + 1] != '<') {  // 16진 문자열
                const size_t e = cs.find('>', i);
                if (e == std::string::npos) break;
                std::string h, s;
                for (size_t k = i + 1; k < e; k++) if (!isWs(cs[k])) h += cs[k];
                if (h.size() % 2) h += '0';
                for (size_t k = 0; k + 1 < h.size(); k += 2) s += static_cast<char>(std::stoi(h.substr(k, 2), nullptr, 16));
                strs.push_back(s); ops.push_back("S"); i = e + 1; continue;
            }
            if (c == '[' || c == ']' || c == '<' || c == '>') {
                if (c == '[') ops.push_back("[");
                else if (c == ']') ops.push_back("]");
                i += (c == '<' || c == '>') && i + 1 < n && cs[i + 1] == c ? 2 : 1;
                continue;
            }
            size_t e = i;
            while (e < n && !isWs(cs[e]) && std::string("()<>[]/").find(cs[e]) == std::string::npos) e++;
            if (c == '/') { e = i + 1; while (e < n && !isWs(cs[e]) && std::string("()<>[]/").find(cs[e]) == std::string::npos) e++; ops.push_back(cs.substr(i, e - i)); i = e; continue; }
            const std::string tok = cs.substr(i, e - i);
            i = e;
            if (tok.empty()) { i++; continue; }
            if (isDigit(tok[0]) || tok[0] == '-' || tok[0] == '+' || tok[0] == '.') { ops.push_back(tok); continue; }
            // 연산자
            auto num = [&](int back) { const int k = static_cast<int>(ops.size()) - back; return k >= 0 ? std::atof(ops[k].c_str()) : 0.0; };
            if (tok == "Tf") {
                if (ops.size() >= 2) {
                    const std::string nm = ops[ops.size() - 2].substr(1);
                    auto f = fonts.find(nm);
                    cur = (f != fonts.end() && cmaps_.count(f->second)) ? &cmaps_[f->second] : nullptr;
                }
            } else if (tok == "Tm") moveY(num(2));
            else if (tok == "Td" || tok == "TD") { if (std::abs(num(1)) > 2.0) { flush(); } }
            else if (tok == "T*") flush();
            else if (tok == "Tj" || tok == "'" || tok == "\"") { if (!strs.empty()) decode(strs.back()); }
            else if (tok == "TJ") {
                // [ (a) -120 (b) ... ] : 큰 음수 간격은 띄어쓰기
                size_t si = strs.size();
                int cnt = 0;
                for (size_t k = ops.size(); k-- > 0;) { if (ops[k] == "[") break; if (ops[k] == "S") cnt++; }
                si -= cnt;
                size_t sk = si;
                for (size_t k = 0; k < ops.size(); k++) {
                    if (ops[k] == "S") { if (sk < strs.size()) decode(strs[sk++]); }
                    else if (!ops[k].empty() && (isDigit(ops[k][0]) || ops[k][0] == '-') && std::atof(ops[k].c_str()) < -250 && !line.empty() && line.back() != ' ') line += ' ';
                }
            } else if (tok == "ET") flush();
            ops.clear(); strs.clear();
        }
        flush();
        return out;
    }
};

// ---------------------------------------------------------------- 확장자에 맞게 글 읽기
inline std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }

inline std::string extractText(const std::string& path) {
    const size_t dot = path.rfind('.');
    const std::string ext = dot == std::string::npos ? "" : lower(path.substr(dot + 1));
    if (ext == "docx") return readDocx(path);
    if (ext == "pdf") return PdfReader(path).text();
    const Bytes b = readFile(path);  // txt 등
    return std::string(b.begin(), b.end());
}

}  // namespace doc
