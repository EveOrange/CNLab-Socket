#include "common.h"
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {
constexpr std::size_t chunk = 65536;
bool length(const std::string& s, uint64_t& n) {
    n = 0;
    if (s.empty()) return false;
    for (char c : s) {
        if (c < '0' || c > '9' ||
            n > (std::numeric_limits<uint64_t>::max() - (c - '0')) / 10) return false;
        n = n * 10 + (c - '0');
    }
    return true;
}
bool error(const std::string& s) { return s.size() > 4 && s.compare(0, 4, "ERR ") == 0; }
bool response(int s, std::string& reply) {
    if (!recv_line(s, reply)) return false;
    std::cout << reply << '\n';
    return true;
}
// Open each parent separately, refusing symlinks even in intermediate components.
int parent(int root, const std::string& path, std::string& leaf) {
    if (path.empty() || path.front() == '/' || path.back() == '/') return -1;
    std::vector<std::string> parts;
    std::size_t depth = 0;
    std::istringstream in(path);
    std::string p;
    while (std::getline(in, p, '/')) {
        if (p == "..") {
            if (depth == 0) return -1;
            --depth;
            parts.push_back(p);
        } else if (!p.empty() && p != ".") {
            ++depth;
            parts.push_back(p);
        } else if (p == ".") parts.push_back(p);
    }
    if (parts.empty() || parts.back() == "." || parts.back() == "..") return -1;
    int dir = dup(root);
    for (std::size_t i = 0; dir >= 0 && i + 1 < parts.size(); ++i) {
        int next = openat(dir, parts[i].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        close(dir);
        dir = next;
    }
    leaf = parts.back();
    return dir;
}
bool transfer(int s, int root, const std::string& path, bool upload) {
    std::string leaf, reply;
    int dir = parent(root, path, leaf);
    if (dir < 0) { std::cerr << "Local path rejected: " << path << '\n'; return true; }
    int file = openat(dir, leaf.c_str(), upload ? O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC
                                             : O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0666);
    if (file < 0) { perror("local file"); close(dir); return true; }
    struct stat st{};
    if (fstat(file, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
        std::cerr << "Not a regular file\n"; close(file);
        if (!upload) unlinkat(dir, leaf.c_str(), 0);
        close(dir); return true;
    }
    uint64_t n = upload ? static_cast<uint64_t>(st.st_size) : 0;
    std::string request = (upload ? "PUT " : "GET ") + path;
    if (upload) request += " " + std::to_string(n);
    bool alive = send_line(s, request) && response(s, reply);
    bool complete = false;
    if (alive && error(reply)) {
        // Rejected PUT: do not send payload. Rejected GET: remove the local placeholder.
    } else if (alive) {
        alive = upload ? reply == "READY" : reply.compare(0, 3, "OK ") == 0 && length(reply.substr(3), n);
        char buffer[chunk];
        while (alive && n) {
            std::size_t count = static_cast<std::size_t>(std::min<uint64_t>(n, chunk));
            if (upload) {
                ssize_t got;
                do { got = read(file, buffer, count); } while (got < 0 && errno == EINTR);
                if (got <= 0) { alive = false; break; }
                count = static_cast<std::size_t>(got);
                alive = send_all(s, buffer, count);
            } else {
                alive = recv_exact(s, buffer, count);
                std::size_t done = 0;
                while (alive && done < count) {
                    ssize_t written = write(file, buffer + done, count - done);
                    if (written < 0 && errno == EINTR) continue;
                    if (written <= 0) { alive = false; break; }
                    done += static_cast<std::size_t>(written);
                }
            }
            n -= count;
        }
        if (alive && upload) alive = response(s, reply) && (reply == "OK" || error(reply));
        complete = alive;
    }
    if (close(file) < 0) { alive = false; complete = false; }
    if (!upload && !complete) unlinkat(dir, leaf.c_str(), 0);
    close(dir);
    return alive;
}
void help() {
    std::cout << "ping | ls | pwd | cd path | mkdir path | rmdir path | touch path | rm path\n"
                 "get file [file ...] | put file [file ...] | quit | help\n"
                 "Local files: client_files/; relative paths without spaces; no overwrite.\n";
}
}

int main() {
    int root = open("client_files", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (root < 0) { perror("client_files"); return 1; }
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { perror("socket"); close(root); return 1; }
    sockaddr_in a{};
    a.sin_family = AF_INET; a.sin_port = htons(9000);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a) < 0) {
        perror("connect"); close(s); close(root); return 1;
    }
    bool alive = true, quit = false;
    std::string line, reply;
    while (alive && !quit) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) line = "quit";
        if (line.size() > 4096 || line.find('\r') != std::string::npos ||
            line.find('\0') != std::string::npos) {
            std::cerr << "Invalid command line\n"; continue;
        }
        std::istringstream in(line);
        std::vector<std::string> args;
        std::string word;
        while (in >> word) args.push_back(word);
        if (args.empty()) continue;
        const std::string& cmd = args[0];
        bool files = cmd == "get" || cmd == "put";
        bool single = cmd == "cd" || cmd == "mkdir" || cmd == "rmdir" || cmd == "touch" || cmd == "rm";
        bool plain = cmd == "ping" || cmd == "ls" || cmd == "pwd" || cmd == "quit" || cmd == "help";
        if ((!files && !single && !plain) || (files && args.size() < 2) ||
            (single && args.size() != 2) || (plain && args.size() != 1)) {
            std::cerr << "Invalid command; use help\n"; continue;
        }
        if (cmd == "help") { help(); continue; }
        if (files) {
            for (std::size_t i = 1; alive && i < args.size(); ++i) {
                if (args[i].size() + 26 > 4096) { std::cerr << "Path too long\n"; continue; }
                alive = transfer(s, root, args[i], cmd == "put");
            }
            continue;
        }
        std::string request = cmd;
        for (char& c : request) c = static_cast<char>(c - 'a' + 'A');
        if (single) request += " " + args[1];
        alive = send_line(s, request) && response(s, reply);
        if (!alive || error(reply)) continue;
        if (cmd == "ls") {
            uint64_t n = 0;
            alive = reply.compare(0, 3, "OK ") == 0 && length(reply.substr(3), n);
            char buffer[chunk];
            while (alive && n) {
                auto count = static_cast<std::size_t>(std::min<uint64_t>(n, chunk));
                alive = recv_exact(s, buffer, count);
                if (alive) std::cout.write(buffer, count);
                n -= count;
            }
        } else if (cmd == "ping") alive = reply == "OK PONG";
        else if (cmd == "pwd") alive = reply.size() > 3 && reply.compare(0, 3, "OK ") == 0;
        else { alive = reply == "OK"; quit = alive && cmd == "quit"; }
    }
    if (!alive) std::cerr << "Protocol error, transfer failure or connection closed; ending session\n";
    close(s); close(root);
    return alive ? 0 : 1;
}
