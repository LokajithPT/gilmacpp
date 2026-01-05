#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <sstream>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <iomanip>

namespace fs = std::filesystem;

// --- PRETTY PRINTING CONSTANTS ---
const std::string RESET   = "\033[0m";
const std::string RED     = "\033[31m";
const std::string GREEN   = "\033[32m";
const std::string YELLOW  = "\033[33m";
const std::string BLUE    = "\033[34m";
const std::string MAGENTA = "\033[35m";
const std::string CYAN    = "\033[36m";
const std::string BOLD    = "\033[1m";

void log_info(const std::string& msg) { std::cout << CYAN << "[i] " << RESET << msg << std::endl; }
void log_success(const std::string& msg) { std::cout << GREEN << "[+] " << RESET << msg << std::endl; }
void log_warn(const std::string& msg) { std::cout << YELLOW << "[!] " << RESET << msg << std::endl; }
void log_error(const std::string& msg) { std::cerr << RED << "[x] " << RESET << msg << std::endl; }
void log_step(const std::string& msg) { std::cout << MAGENTA << ">> " << RESET << msg << std::endl; }

void print_banner() {
    std::cout << BOLD << BLUE << "\n========================================" << RESET << std::endl;
    std::cout << BOLD << BLUE << "       ⚡  GILMA SYNC v1.0  ⚡" << RESET << std::endl;
    std::cout << BOLD << BLUE << "========================================" << RESET << std::endl;
}

// --- HASHER ---
std::string hasher(const std::string &filepath) {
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
  for (unsigned int i = 0; i < len; i++) ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
  return ss.str();
}

std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \n\r\t");
    if (std::string::npos == first) return str;
    size_t last = str.find_last_not_of(" \n\r\t");
    return str.substr(first, (last - first + 1));
}

// --- IGNORE CHECKER ---
bool is_ignored(const fs::path& path, const std::vector<std::string>& ignored_files, const std::vector<std::string>& ignored_dirs) {
    std::string filename = path.filename().string();
    for (const auto& f : ignored_files) {
        if (f == filename) return true;
    }
    for (const auto& part : path) {
        std::string part_str = part.string();
        for (const auto& d : ignored_dirs) {
            if (part_str == d) return true;
        }
    }
    return false;
}

const size_t CHUNK_SIZE = 65536; // 64KB

int main(int argc, char *argv[]) {
  print_banner();

  if (argc < 2) {
      std::cout << "Usage:\n  " << GREEN << "gilma vechuko" << RESET << " [project_name]\n  " << GREEN << "gilma vangiko" << RESET << std::endl;
      return 1;
  }

  std::string command = argv[1];
  uint8_t mode = 0;

  if (command == "vechuko") mode = 1;
  else if (command == "vangiko") mode = 2;
  else {
      log_error("Unknown command: " + command);
      return 1;
  }

  int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in serverAddress;
  serverAddress.sin_family = AF_INET;
  serverAddress.sin_port = htons(8989);
  inet_pton(AF_INET, "100.104.132.24", &serverAddress.sin_addr.s_addr);

  log_step("Connecting to server...");
  if (connect(clientSocket, (struct sockaddr *)&serverAddress, sizeof(serverAddress)) < 0) {
      log_error("Connection failed. Is the server running?");
      return 1;
  }
  log_success("Connected!");

  send(clientSocket, &mode, 1, 0);

  // ==========================================
  // VECHUKO (PUSH)
  // ==========================================
  if (mode == 1) {
      std::string project_name = "";
      std::string config_file = ".gilmaconfig";
      std::vector<std::string> ignored_files;
      std::vector<std::string> ignored_dirs;
      std::string ignore_section_raw = "ignore:\n"; 
      bool has_ignores_in_file = false;

      std::ifstream conf_in(config_file);
      std::string cached_name = "";
      if (conf_in) {
          std::string line;
          bool reading_ignores = false;
          if (std::getline(conf_in, line)) cached_name = trim(line);

          while (std::getline(conf_in, line)) {
              std::string trimmed = trim(line);
              if (trimmed == "ignore:") {
                  reading_ignores = true;
                  has_ignores_in_file = true;
                  continue;
              }
              if (reading_ignores && !trimmed.empty()) {
                  ignore_section_raw += line + "\n";
                  if (trimmed.rfind("file ", 0) == 0) ignored_files.push_back(trim(trimmed.substr(5)));
                  else if (trimmed.rfind("dir ", 0) == 0) ignored_dirs.push_back(trim(trimmed.substr(4)));
              }
          }
      }
      conf_in.close();

      if (argc >= 3) {
          project_name = argv[2];
          std::ofstream conf_out(config_file);
          conf_out << project_name << "\n";
          if (has_ignores_in_file) conf_out << ignore_section_raw;
          else conf_out << "ignore:\n";
          conf_out.close();
      } else {
          project_name = cached_name;
      }

      if (project_name.empty() || project_name == "ignore:") {
          log_error("No project name specified.");
          std::cout << "First run: " << GREEN << "gilma vechuko <project_name>" << RESET << std::endl;
          return 1;
      }
      
      std::cout << "Project: " << BOLD << project_name << RESET << std::endl;
      if (!ignored_files.empty() || !ignored_dirs.empty()) {
          log_info("Ignoring " + std::to_string(ignored_files.size()) + " files and " + std::to_string(ignored_dirs.size()) + " directories.");
      }

      uint32_t len = project_name.size();
      uint32_t net_len = htonl(len);
      send(clientSocket, &net_len, 4, 0);
      send(clientSocket, project_name.c_str(), len, 0);

      log_step("Scanning and hashing files...");
      std::string manifest = "";
      int file_count = 0;
      for (const auto &entry : fs::recursive_directory_iterator(".")) {
          if (fs::is_regular_file(entry)) {
              std::string p = entry.path().string();
              if (p.find(".gilma") != std::string::npos) continue; 
              if (is_ignored(entry.path(), ignored_files, ignored_dirs)) continue;
              manifest += p + " : " + hasher(p) + "\n";
              file_count++;
          }
      }
      log_success("Scanned " + std::to_string(file_count) + " files.");
      
      uint32_t m_len = manifest.size();
      uint32_t net_m_len = htonl(m_len);
      send(clientSocket, &net_m_len, 4, 0);
      send(clientSocket, manifest.c_str(), m_len, 0);

      log_step("Waiting for server analysis...");
      uint32_t net_req_count;
      recv(clientSocket, &net_req_count, 4, 0);
      uint32_t req_count = ntohl(net_req_count);

      if (req_count > 0) {
          log_warn("Server requested " + std::to_string(req_count) + " updates.");

          uint32_t net_list_len;
          recv(clientSocket, &net_list_len, 4, 0);
          uint32_t list_len = ntohl(net_list_len);
          std::vector<char> buf(list_len + 1);
          recv(clientSocket, buf.data(), list_len, 0);
          buf[list_len] = '\0';
          
          std::stringstream ss(buf.data());
          std::string fname;
          int current_upload = 0;
          while (std::getline(ss, fname, '\n')) {
              fname = trim(fname);
              if (fname.empty()) continue;
              current_upload++;
              
              std::cout << CYAN << " [" << current_upload << "/" << req_count << "] " << RESET << fname << "... " << std::flush;
              std::ifstream infile(fname, std::ios::binary);
              infile.seekg(0, std::ios::end);
              uint32_t fsize = infile.tellg();
              infile.seekg(0, std::ios::beg);

              uint32_t n_len = fname.size();
              uint32_t net_n_len = htonl(n_len);
              send(clientSocket, &net_n_len, 4, 0);
              send(clientSocket, fname.c_str(), n_len, 0);

              uint32_t net_fsize = htonl(fsize);
              send(clientSocket, &net_fsize, 4, 0);

              char fbuf[CHUNK_SIZE];
              while (infile.read(fbuf, sizeof(fbuf)) || infile.gcount() > 0) {
                  if (infile.gcount() > 0) {
                      send(clientSocket, fbuf, infile.gcount(), 0);
                  }
                  if (!infile) break;
              }
              std::cout << GREEN << "OK" << RESET << std::endl;
          }
      } else {
          log_success("Project is fully synced!");
      }
      
  }

  // ==========================================
  // VANGIKO (PULL)
  // ==========================================
  else if (mode == 2) {
      log_step("Retrieving project list...");
      uint32_t net_list_len;
      recv(clientSocket, &net_list_len, 4, 0);
      uint32_t list_len = ntohl(net_list_len);
      
      std::vector<char> buf(list_len + 1);
      recv(clientSocket, buf.data(), list_len, 0);
      buf[list_len] = '\0';
      
      std::cout << "\n" << BOLD << "Available Projects:" << RESET << std::endl;
      std::vector<std::string> projects;
      std::stringstream ss(buf.data());
      std::string line;
      int i = 1;
      while (std::getline(ss, line, '\n')) {
          line = trim(line);
          if (!line.empty()) {
              std::cout << CYAN << " [" << i++ << "] " << RESET << line << std::endl;
              projects.push_back(line);
          }
      }

      if (projects.empty()) {
          log_warn("No projects found on server.");
          return 0;
      }

      int choice;
      std::cout << "\nSelect project # to Pull: ";
      std::cin >> choice;

      if (choice < 1 || choice > projects.size()) {
          log_error("Invalid choice.");
          return 1;
      }

      std::string selected = projects[choice - 1];
      uint32_t sel_len = selected.size();
      uint32_t net_sel_len = htonl(sel_len);
      send(clientSocket, &net_sel_len, 4, 0);
      send(clientSocket, selected.c_str(), sel_len, 0);

      uint32_t net_file_count;
      recv(clientSocket, &net_file_count, 4, 0);
      uint32_t file_count = ntohl(net_file_count);
      
      log_info("Downloading " + std::to_string(file_count) + " files...");

      for (int k = 0; k < file_count; k++) {
          uint32_t net_n_len;
          recv(clientSocket, &net_n_len, 4, 0);
          uint32_t n_len = ntohl(net_n_len);
          std::vector<char> n_buf(n_len + 1);
          recv(clientSocket, n_buf.data(), n_len, 0);
          n_buf[n_len] = '\0';
          std::string fname(n_buf.data());

          uint32_t net_fsize;
          recv(clientSocket, &net_fsize, 4, 0);
          uint32_t fsize = ntohl(net_fsize);

          std::cout << CYAN << " [" << (k+1) << "/" << file_count << "] " << RESET << fname << " ... " << std::flush;

          fs::path p = fname;
          if (p.has_parent_path()) fs::create_directories(p.parent_path());
          std::ofstream out(fname, std::ios::binary);

          char fbuf[CHUNK_SIZE];
          uint32_t received = 0;
          while (received < fsize) {
              size_t to_read = std::min((uint64_t)CHUNK_SIZE, (uint64_t)(fsize - received));
              int bytes = recv(clientSocket, fbuf, to_read, 0);
              if (bytes <= 0) break;
              out.write(fbuf, bytes);
              received += bytes;
          }
          std::cout << GREEN << "OK" << RESET << std::endl;
      }
      log_success("Pull complete!");
  }

  close(clientSocket);
  return 0;
}
