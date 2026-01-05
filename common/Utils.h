#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <vector>
#include <iostream>
#include <filesystem>

namespace Utils {
    // Constants
    const size_t CHUNK_SIZE = 65536;

    // ANSI Colors
    const std::string RESET   = "\033[0m";
    const std::string GREEN   = "\033[32m";
    const std::string BLUE    = "\033[34m";
    const std::string CYAN    = "\033[36m";
    const std::string RED     = "\033[31m";
    const std::string YELLOW  = "\033[33m";
    const std::string MAGENTA = "\033[35m";
    const std::string BOLD    = "\033[1m";

    std::string calculate_hash(const std::string& filepath);
    std::string calculate_hash_from_buffer(const char* buffer, size_t size);
    std::string trim(const std::string& str);
    std::vector<std::string> get_file_chunks(const std::string& filepath); // NEW: Get hashes of all 64KB chunks
    
    // Logging helpers
    void log_info(const std::string& msg);
    void log_success(const std::string& msg);
    void log_error(const std::string& msg);
    void log_step(const std::string& msg);
    void log_warn(const std::string& msg);
    void log_action(const std::string& msg);
    void log_server(const std::string& msg);
}

#endif