// server.h - 웹 화면과 C++ 엔진을 연결하는 작은 서버 (127.0.0.1 에서만 열려요)
//   GET  /            웹 화면(web/index.html)과 정적 파일
//   POST /upload      docx/txt 파일을 받아 C++이 글을 읽어서 돌려줘요
//   POST /convert     사람이 고른 영역들을 받아 C++이 보호 화면으로 바꿔서 돌려줘요
#pragma once
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "docfile.h"
#include "region.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
static inline void closeSock(sock_t s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
static inline void closeSock(sock_t s) { close(s); }
#endif

class WebServer {
public:
    explicit WebServer(int port = 8080, std::string webDir = "web") : port_(port), web_(std::move(webDir)) {}

    void run() {
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
        sock_t srv = socket(AF_INET, SOCK_STREAM, 0);
        int on = 1;
        setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof(on));
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(static_cast<unsigned short>(port_));
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(srv, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) throw std::runtime_error("포트 " + std::to_string(port_) + " 를 열 수 없어요 (이미 사용 중?)");
        listen(srv, 8);
        std::cout << "\n웹 화면이 열렸어요: http://localhost:" << port_ << "   (끝내려면 Ctrl+C)\n" << std::flush;
        while (true) {
            sock_t c = accept(srv, nullptr, nullptr);
            if (c < 0) continue;
            try { handle(c); } catch (const std::exception& e) { std::cerr << "[요청 오류] " << e.what() << "\n"; }
            closeSock(c);
        }
    }

private:
    int port_;
    std::string web_;

    static void sendAll(sock_t c, const std::string& s) {
        size_t off = 0;
        while (off < s.size()) {
            const int n = static_cast<int>(send(c, s.data() + off, s.size() - off, 0));
            if (n <= 0) return;
            off += static_cast<size_t>(n);
        }
    }
    static void reply(sock_t c, int code, const std::string& type, const std::string& body) {
        const char* msg = code == 200 ? "OK" : (code == 404 ? "Not Found" : "Bad Request");
        sendAll(c, "HTTP/1.1 " + std::to_string(code) + " " + msg + "\r\nContent-Type: " + type +
                       "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n" + body);
    }
    static std::string mime(const std::string& p) {
        auto ends = [&](const char* e) { const size_t n = std::strlen(e); return p.size() >= n && p.compare(p.size() - n, n, e) == 0; };
        if (ends(".html")) return "text/html; charset=utf-8";
        if (ends(".mjs") || ends(".js")) return "text/javascript";
        if (ends(".css")) return "text/css";
        if (ends(".png")) return "image/png";
        return "application/octet-stream";
    }

    void handle(sock_t c) {
        std::string req;
        char buf[65536];
        size_t hdrEnd = std::string::npos;
        while (hdrEnd == std::string::npos) {
            const int n = static_cast<int>(recv(c, buf, sizeof(buf), 0));
            if (n <= 0) return;
            req.append(buf, static_cast<size_t>(n));
            hdrEnd = req.find("\r\n\r\n");
            if (req.size() > 65536 && hdrEnd == std::string::npos) return;
        }
        const std::string head = req.substr(0, hdrEnd);
        const size_t sp1 = head.find(' '), sp2 = head.find(' ', sp1 + 1);
        const std::string method = head.substr(0, sp1), target = head.substr(sp1 + 1, sp2 - sp1 - 1);
        size_t clen = 0;
        const size_t cl = lowerFind(head, "content-length:");
        if (cl != std::string::npos) clen = static_cast<size_t>(std::atoll(head.c_str() + cl + 15));
        if (clen > 200u * 1024 * 1024) return reply(c, 400, "text/plain", "too large");
        std::string body = req.substr(hdrEnd + 4);
        while (body.size() < clen) {
            const int n = static_cast<int>(recv(c, buf, sizeof(buf), 0));
            if (n <= 0) break;
            body.append(buf, static_cast<size_t>(n));
        }
        const std::string path = target.substr(0, target.find('?'));
        if (method == "GET") return serveFile(c, path);
        if (method == "POST" && path == "/upload") return upload(c, target, body);
        if (method == "POST" && path == "/convert") return convert(c, body);
        reply(c, 404, "text/plain", "not found");
    }
    static size_t lowerFind(const std::string& s, const std::string& key) {
        std::string l = s;
        for (auto& ch : l) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return l.find(key);
    }
    void serveFile(sock_t c, std::string path) {
        if (path == "/") path = "/index.html";
        if (path.find("..") != std::string::npos) return reply(c, 404, "text/plain", "not found");
        std::ifstream f(web_ + path, std::ios::binary);
        if (!f) return reply(c, 404, "text/plain", "not found");
        std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        reply(c, 200, mime(path), data);
    }
    void upload(sock_t c, const std::string& target, const std::string& body) {
        std::string ext = "txt";
        const size_t q = target.find("ext=");
        if (q != std::string::npos) ext = target.substr(q + 4, 4);
        const std::string tmp = "results/upload." + ext;
        { std::ofstream f(tmp, std::ios::binary); f.write(body.data(), static_cast<std::streamsize>(body.size())); }
        try {
            const std::string text = doc::extractText(tmp);
            std::cout << "[불러오기] ." << ext << " 파일 " << body.size() << "바이트에서 글 " << text.size() << "바이트를 읽었어요 (C++)\n" << std::flush;
            reply(c, 200, "text/plain; charset=utf-8", text);
        } catch (const std::exception& e) { reply(c, 400, "text/plain; charset=utf-8", e.what()); }
    }
    static uint32_t rd32(const std::string& b, size_t& p) {
        if (p + 4 > b.size()) throw std::runtime_error("요청 데이터가 짧아요");
        const uint32_t v = static_cast<unsigned char>(b[p]) | (static_cast<unsigned char>(b[p + 1]) << 8) | (static_cast<unsigned char>(b[p + 2]) << 16) | (static_cast<uint32_t>(static_cast<unsigned char>(b[p + 3])) << 24);
        p += 4;
        return v;
    }
    static void wr32(std::string& o, uint32_t v) { for (int i = 0; i < 4; i++) o += static_cast<char>((v >> (8 * i)) & 255); }
    static void wrBytes(std::string& o, const std::vector<uint8_t>& v) { o.append(reinterpret_cast<const char*>(v.data()), v.size()); }

    void convert(sock_t c, const std::string& body) {
        try {
            size_t p = 0;
            const uint32_t n = rd32(body, p);
            if (n == 0 || n > 64) throw std::runtime_error("영역 개수가 올바르지 않아요");
            std::string out;
            wr32(out, n);
            int m1 = 0, m2 = 0;
            for (uint32_t i = 0; i < n; i++) {
                RegionJob job;
                job.method = static_cast<int>(rd32(body, p));
                job.w = static_cast<int>(rd32(body, p));
                job.h = static_cast<int>(rd32(body, p));
                const size_t sz = static_cast<size_t>(job.w) * job.h;
                if (job.w <= 0 || job.h <= 0 || sz > 4000000 || p + sz > body.size()) throw std::runtime_error("영역 그림이 올바르지 않아요");
                job.gray.assign(body.begin() + static_cast<long>(p), body.begin() + static_cast<long>(p + sz));
                p += sz;
                (job.method == 1 ? m1 : m2)++;
                // 영역마다 두 방법(① 프레임 교대, ② 움직이는 글자)을 모두 만들어서 돌려줘요 (웹에서 나란히 비교)
                for (int m = 1; m <= 2; m++) {
                    RegionJob j2 = job;
                    j2.method = m;
                    const RegionResult r = RegionProcessor::process(j2, 7 + i);
                    wr32(out, static_cast<uint32_t>(r.method));
                    wr32(out, static_cast<uint32_t>(r.w));
                    wr32(out, static_cast<uint32_t>(r.h));
                    wr32(out, static_cast<uint32_t>(r.frames.size()));
                    for (const auto& f : r.frames) wrBytes(out, f);
                    wrBytes(out, r.human);
                    wrBytes(out, r.camera);
                }
            }
            std::cout << "[변환] 영역 " << n << "개 처리 (방법 ① " << m1 << "개, 방법 ② " << m2 << "개) -> " << out.size() / 1024 << "KB 응답 (C++)\n" << std::flush;
            reply(c, 200, "application/octet-stream", out);
        } catch (const std::exception& e) { reply(c, 400, "text/plain; charset=utf-8", e.what()); }
    }
};
