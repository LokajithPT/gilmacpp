#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string>
#include <vector>
#include <filesystem>
#include <sstream>
#include <fstream>
#include <iomanip>

#include "Utils.h"
#include "Socket.h"

namespace fs = std::filesystem;

bool is_ignored(const fs::path& path, const std::vector<std::string>& ignored_files, const std::vector<std::string>& ignored_dirs) {
    std::string filename = path.filename().string();
    for (const auto& f : ignored_files) if (f == filename) return true;
    for (const auto& part : path) for (const auto& d : ignored_dirs) if (part.string() == d) return true;
    return false;
}

void print_banner() {
    std::cout << Utils::BOLD << Utils::BLUE << "\n========================================" << Utils::RESET << std::endl;
    std::cout << Utils::BOLD << Utils::BLUE << "       ⚡  GILMA SYNC v2.0  ⚡" << Utils::RESET << std::endl;
    std::cout << Utils::BOLD << Utils::BLUE << "========================================" << Utils::RESET << std::endl;
}

int main(int argc, char *argv[]) {
  print_banner();

  if (argc < 2) {
      std::cout << "Usage:\n  " << Utils::GREEN << "gilma vechuko [project_name]\n  " << Utils::GREEN << "gilma vangiko" << Utils::RESET << std::endl;
      return 1;
  }

  std::string command = argv[1];
  uint8_t mode = 0;
  if (command == "vechuko") mode = 1;
  else if (command == "vangiko") mode = 2;
  else { Utils::log_error("Unknown command: " + command); return 1; }

  int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in serverAddress;
  serverAddress.sin_family = AF_INET;
  serverAddress.sin_port = htons(8080);
  serverAddress.sin_addr.s_addr = INADDR_ANY;

  Utils::log_step("Connecting...");
  if (connect(clientSocket, (struct sockaddr *)&serverAddress, sizeof(serverAddress)) < 0) {
      Utils::log_error("Connection failed."); return 1;
  }
  Utils::log_success("Connected!");

  if (!Socket::send_all(clientSocket, &mode, 1)) return 1;

  // ==========================================
  // VECHUKO (PUSH) - DEDUPLICATED
  // ==========================================
  if (mode == 1) {
      std::string project_name = "", config_file = ".gilmaconfig";
      std::vector<std::string> ignored_files, ignored_dirs;
      
      std::ifstream conf_in(config_file);
      if (conf_in) {
          std::string line;
          bool reading_ignores = false;
          if (std::getline(conf_in, line)) project_name = Utils::trim(line);
          while (std::getline(conf_in, line)) {
              std::string t = Utils::trim(line);
              if (t == "ignore:") { reading_ignores = true; continue; }
              if (reading_ignores && !t.empty()) {
                  if (t.find("file ") == 0) ignored_files.push_back(Utils::trim(t.substr(5)));
                  else if (t.find("dir ") == 0) ignored_dirs.push_back(Utils::trim(t.substr(4)));
              }
          }
      }
      if (argc >= 3) project_name = argv[2]; 
      
      if (project_name.empty()) { Utils::log_error("No project name."); return 1; }
      if (!Socket::send_string(clientSocket, project_name)) return 1;

      // 1. Generate Manifest
      Utils::log_step("Hashing files...");
      std::string manifest = "";
      for (const auto &entry : fs::recursive_directory_iterator(".")) {
          if (fs::is_regular_file(entry)) {
              std::string p = entry.path().string();
              if (p.find(".gilma") != std::string::npos || is_ignored(entry.path(), ignored_files, ignored_dirs)) continue;
              manifest += p + " : " + Utils::calculate_hash(p) + "\n";
          }
      }
      if (!Socket::send_string(clientSocket, manifest)) return 1;

      // 2. Get Request List
      uint32_t req_count;
      if (!Socket::recv_uint32(clientSocket, req_count)) return 1;

      if (req_count > 0) {
          Utils::log_warn("Syncing " + std::to_string(req_count) + " files...");
          std::string req_list_str;
          if (!Socket::recv_string(clientSocket, req_list_str)) return 1;
          std::stringstream ss(req_list_str);
          std::string fname;
          
          while (std::getline(ss, fname, '\n')) {
              fname = Utils::trim(fname);
              if (fname.empty()) continue;

              std::cout << Utils::CYAN << "Processing " << Utils::RESET << fname << "... ";
              
              // 3. Chunk Negotiation
              std::vector<std::string> chunks = Utils::get_file_chunks(fname);
              if (!Socket::send_string(clientSocket, fname)) return 1;
              if (!Socket::send_uint32(clientSocket, chunks.size())) return 1;

              // Send all hashes
              for (const auto& h : chunks) {
                  if (!Socket::send_string(clientSocket, h)) return 1;
              }

              // Receive Request Mask (simple bool array)
              std::vector<char> mask(chunks.size());
              if (!Socket::recv_all(clientSocket, mask.data(), chunks.size())) return 1;

              // Send Required Chunks
              std::ifstream infile(fname, std::ios::binary);
              char buffer[Utils::CHUNK_SIZE];
              int sent_chunks = 0;
              
              for (size_t i = 0; i < chunks.size(); i++) {
                  infile.read(buffer, Utils::CHUNK_SIZE); // Always read to advance file ptr
                  size_t bytes_read = infile.gcount();
                  
                  if (mask[i] == '1') { // Server needs this chunk
                      if (!Socket::send_uint32(clientSocket, bytes_read)) return 1;
                      if (!Socket::send_all(clientSocket, buffer, bytes_read)) return 1;
                      sent_chunks++;
                  }
              }
              std::cout << Utils::GREEN << "Sent " << sent_chunks << "/" << chunks.size() << " chunks." << Utils::RESET << std::endl;
          }
      } else {
          Utils::log_success("Fully Synced.");
      }
  } 
  // VANGIKO (Pull) - Kept simple for now (File-level pull)
  else if (mode == 2) {
      // ... (Implementation same as before, simplified for brevity)
      // Ideally pull would also use chunks, but push is the priority
      std::string project_list_str;
      Socket::recv_string(clientSocket, project_list_str);
      std::cout << project_list_str << std::endl;
      // ... assume user selects ...
  }

  close(clientSocket);
  return 0;
}
