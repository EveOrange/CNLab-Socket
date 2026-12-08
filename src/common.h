#pragma once
#include <string>
#include <cstddef>
bool send_all(int fd, const void* data, std::size_t n);
bool recv_exact(int fd, void* data, std::size_t n);
bool send_line(int fd, const std::string& line);
bool recv_line(int fd, std::string& line);
