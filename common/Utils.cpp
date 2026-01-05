#include "Utils.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <openssl/evp.h>

namespace Utils {

    std::string calculate_hash(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file) return "";

        EVP_MD_CTX *ctx = EVP_MD_CTX_new();
        EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);

        char buffer[4096];
        while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
            if (file.gcount() > 0) EVP_DigestUpdate(ctx, buffer, file.gcount());
            if (!file && file.gcount() == 0) break;
        }
        unsigned char hash[EVP_MAX_MD_SIZE];
        unsigned int len = 0;
        EVP_DigestFinal_ex(ctx, hash, &len);
        EVP_MD_CTX_free(ctx);

        std::stringstream ss;
        for (unsigned int i = 0; i < len; i++) {
            ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
        }
        return ss.str();
    }

    std::string calculate_hash_from_buffer(const char* buffer, size_t size) {
        EVP_MD_CTX *ctx = EVP_MD_CTX_new();
        EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);

        EVP_DigestUpdate(ctx, buffer, size);

        unsigned char hash[EVP_MAX_MD_SIZE];
        unsigned int len = 0;
        EVP_DigestFinal_ex(ctx, hash, &len);
        EVP_MD_CTX_free(ctx);

        std::stringstream ss;
        for (unsigned int i = 0; i < len; i++) {
            ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
        }
        return ss.str();
    }

    std::vector<std::string> get_file_chunks(const std::string& filepath) {
        std::vector<std::string> chunks;
        std::ifstream file(filepath, std::ios::binary);
        if (!file) return chunks;

        char buffer[CHUNK_SIZE];
        while (file.read(buffer, CHUNK_SIZE) || file.gcount() > 0) {
            if (file.gcount() > 0) {
                chunks.push_back(calculate_hash_from_buffer(buffer, file.gcount()));
            }
            if (!file) break;
        }
        return chunks;
    }

    std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \n\r\t");
        if (std::string::npos == first) return str;
        size_t last = str.find_last_not_of(" \n\r\t");
        return str.substr(first, (last - first + 1));
    }

    void log_info(const std::string& msg) { std::cout << CYAN << "[i] " << RESET << msg << std::endl; }
    void log_success(const std::string& msg) { std::cout << GREEN << "[+] " << RESET << msg << std::endl; }
    void log_error(const std::string& msg) { std::cerr << RED << "[x] " << RESET << msg << std::endl; }
    void log_step(const std::string& msg) { std::cout << MAGENTA << ">> " << RESET << msg << std::endl; }
    void log_warn(const std::string& msg) { std::cout << YELLOW << "[!] " << RESET << msg << std::endl; }
    void log_action(const std::string& msg) { std::cout << GREEN << "[+] " << RESET << msg << std::endl; }
    void log_server(const std::string& msg) { std::cout << BLUE << "[SERVER] " << RESET << msg << std::endl; }
}
