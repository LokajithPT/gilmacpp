#include "Socket.h"
#include "Utils.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fstream>
#include <vector>
#include <algorithm>
#include <iostream>

namespace Socket {

    bool send_all(int socket, const void* data, size_t size) {
        size_t total_sent = 0;
        const char* ptr = static_cast<const char*>(data);
        while (total_sent < size) {
            ssize_t sent = send(socket, ptr + total_sent, size - total_sent, 0);
            if (sent <= 0) return false;
            total_sent += sent;
        }
        return true;
    }

    bool recv_all(int socket, void* buffer, size_t size) {
        size_t total_rec = 0;
        char* ptr = static_cast<char*>(buffer);
        while (total_rec < size) {
            ssize_t rec = recv(socket, ptr + total_rec, size - total_rec, 0);
            if (rec <= 0) return false;
            total_rec += rec;
        }
        return true;
    }

    bool send_uint32(int socket, uint32_t value) {
        uint32_t net_val = htonl(value);
        return send_all(socket, &net_val, sizeof(net_val));
    }

    bool recv_uint32(int socket, uint32_t& value) {
        uint32_t net_val;
        if (!recv_all(socket, &net_val, sizeof(net_val))) return false;
        value = ntohl(net_val);
        return true;
    }

    bool send_string(int socket, const std::string& str) {
        if (!send_uint32(socket, str.size())) return false;
        return send_all(socket, str.c_str(), str.size());
    }

    bool recv_string(int socket, std::string& str) {
        uint32_t len;
        if (!recv_uint32(socket, len)) return false;
        std::vector<char> buf(len);
        if (!recv_all(socket, buf.data(), len)) return false;
        str.assign(buf.data(), len);
        return true;
    }

    bool send_file(int socket, const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file) return false;

        file.seekg(0, std::ios::end);
        uint32_t filesize = file.tellg();
        file.seekg(0, std::ios::beg);

        if (!send_uint32(socket, filesize)) return false;

        char buffer[Utils::CHUNK_SIZE];
        while (file.read(buffer, Utils::CHUNK_SIZE) || file.gcount() > 0) {
            if (file.gcount() > 0) {
                if (!send_all(socket, buffer, file.gcount())) return false;
            }
            if (!file) break;
        }
        return true;
    }

    bool recv_file(int socket, const std::string& filepath, uint32_t filesize) {
        std::ofstream file(filepath, std::ios::binary);
        if (!file) return false;

        char buffer[Utils::CHUNK_SIZE];
        size_t total_received = 0;
        while (total_received < filesize) {
            size_t to_read = std::min((uint64_t)Utils::CHUNK_SIZE, (uint64_t)(filesize - total_received));
            if (!recv_all(socket, buffer, to_read)) return false;
            file.write(buffer, to_read);
            total_received += to_read;
        }
        return true;
    }
}