#ifndef SOCKET_H
#define SOCKET_H

#include <string>
#include <vector>
#include <cstdint>

namespace Socket {
    bool send_all(int socket, const void* data, size_t size);
    bool recv_all(int socket, void* buffer, size_t size);

    bool send_uint32(int socket, uint32_t value);
    bool recv_uint32(int socket, uint32_t& value);

    bool send_string(int socket, const std::string& str);
    bool recv_string(int socket, std::string& str);

    bool send_file(int socket, const std::string& filepath);
    bool recv_file(int socket, const std::string& filepath, uint32_t filesize);
}

#endif
