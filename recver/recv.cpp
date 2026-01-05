#include <arpa/inet.h>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <netinet/in.h>
#include <ostream>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <fstream>
#include <iomanip>
#include <openssl/evp.h>
#include <algorithm>

const size_t CHUNK_SIZE = 65536; // 64KB

// --- PRETTY PRINTING ---
const std::string RESET   = "\033[0m";
const std::string GREEN   = "\033[32m";
const std::string BLUE    = "\033[34m";
const std::string YELLOW  = "\033[33m";
const std::string CYAN    = "\033[36m";
const std::string RED     = "\033[31m";

void log_server(const std::string& msg) { std::cout << BLUE << "[SERVER] " << RESET << msg << std::endl; }
void log_action(const std::string& msg) { std::cout << GREEN << "[+] " << RESET << msg << std::endl; }
void log_info(const std::string& msg) { std::cout << CYAN << "[i] " << RESET << msg << std::endl; }
void log_error(const std::string& msg) { std::cerr << RED << "[ERROR] " << RESET << msg << std::endl; }

// --- HASHER FUNCTION ---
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
  unsigned int lenghtofHash = 0;
  EVP_DigestFinal_ex(ctx, hash, &lenghtofHash);
  EVP_MD_CTX_free(ctx);

  std::stringstream ss;
  for (unsigned int i = 0; i < lenghtofHash; i++) {
    ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
  }
  return ss.str();
}

int main() {
  std::map<std::string, std::string> registry_map;

  // 1. SERVER SETUP (Run Once)
  int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
  int opt = 1;
  setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  sockaddr_in serverAddress;
  serverAddress.sin_family = AF_INET;
  serverAddress.sin_port = htons(8989);
  serverAddress.sin_addr.s_addr = INADDR_ANY;

  std::ifstream registry_file("registry.gil");
  if (registry_file) {
    std::string reg_line;
    while (std::getline(registry_file, reg_line)) {
      size_t delimiter_pos = reg_line.find(" : ");
      if (delimiter_pos != std::string::npos) {
        registry_map[reg_line.substr(0, delimiter_pos)] = reg_line.substr(delimiter_pos + 3);
      }
    }
    log_info("Loaded " + std::to_string(registry_map.size()) + " projects from registry.gil.");
  }

  if (bind(serverSocket, (struct sockaddr *)&serverAddress, sizeof(serverAddress)) < 0) {
      log_error("Failed to bind to port 8080.");
      return 1;
  }
  listen(serverSocket, 5);

  log_server("Listening on port 8989...");

  // 2. INFINITE LOOP
  while (true) {
      sockaddr_in clientAddr;
      socklen_t clientAddrLen = sizeof(clientAddr);
      int clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientAddrLen);
      
      if (clientSocket < 0) {
          log_error("Failed to accept connection.");
          continue; // Try again
      }

      // log_server("New connection accepted."); // Optional verbose log

      uint8_t mode;
      if (recv(clientSocket, &mode, 1, 0) <= 0) {
          close(clientSocket);
          continue;
      }

      // ==========================================
      // MODE 1: VECHUKO (Push)
      // ==========================================
      if (mode == 1) {
          uint32_t net_project_name_len;
          if (recv(clientSocket, &net_project_name_len, 4, 0) <= 0) { close(clientSocket); continue; }
          uint32_t project_name_len = ntohl(net_project_name_len);

          std::vector<char> project_name_buf(project_name_len + 1);
          recv(clientSocket, project_name_buf.data(), project_name_len, 0);
          project_name_buf[project_name_len] = '\0';
          std::string project_name(project_name_buf.data());
          
          log_action("Client Pushing: " + project_name);

          std::filesystem::path root = "server_storage";
          root /= project_name;
          std::filesystem::create_directories(root);

          uint32_t networkSize;
          recv(clientSocket, &networkSize, 4, 0);
          uint32_t manifest_size = ntohl(networkSize);
          std::vector<char> buffer(manifest_size + 1);
          
          uint32_t total_rec = 0;
          while(total_rec < manifest_size) {
              total_rec += recv(clientSocket, buffer.data() + total_rec, manifest_size - total_rec, 0);
          }
          buffer[manifest_size] = '\0';

          std::map<std::string, std::string> client_files;
          std::stringstream ss(buffer.data());
          std::string line;
          while (std::getline(ss, line)) {
            size_t delimiter_pos = line.find(" : ");
            if (delimiter_pos != std::string::npos) {
              client_files[line.substr(0, delimiter_pos)] = line.substr(delimiter_pos + 3);
            }
          }

          std::map<std::string, std::string> server_local_manifest;
          std::ifstream server_gilma(root / ".gilma");
          if (server_gilma) {
            while (std::getline(server_gilma, line)) {
              size_t pos = line.find(" : ");
              if (pos != std::string::npos) {
                server_local_manifest[line.substr(0, pos)] = line.substr(pos + 3);
              }
            }
          }

          std::vector<std::string> files_to_request;
          for (const auto &pair : client_files) {
            if (server_local_manifest.find(pair.first) == server_local_manifest.end() || 
                server_local_manifest[pair.first] != pair.second) {
              files_to_request.push_back(pair.first);
            }
          }

          uint32_t num_requests = files_to_request.size();
          uint32_t network_num_requests = htonl(num_requests);
          send(clientSocket, &network_num_requests, 4, 0);

          std::string requested_files_list = "";
          for (const std::string &filename : files_to_request) {
            requested_files_list += filename + "\n";
          }

          uint32_t list_size = requested_files_list.size();
          uint32_t network_list_lize = htonl(list_size);
          send(clientSocket, &network_list_lize, 4, 0);
          send(clientSocket, requested_files_list.c_str(), list_size, 0);

          if (num_requests > 0) {
              log_info("Requesting " + std::to_string(num_requests) + " files...");
              for (uint32_t i = 0; i < num_requests; i++) {
                uint32_t net_name_len;
                if (recv(clientSocket, &net_name_len, 4, 0) <= 0) break;
                uint32_t name_len = ntohl(net_name_len);

                std::vector<char> name_buf(name_len + 1);
                recv(clientSocket, name_buf.data(), name_len, 0);
                name_buf[name_len] = '\0';
                std::string filename(name_buf.data());

                uint32_t net_filesize;
                recv(clientSocket, &net_filesize, 4, 0);
                uint32_t filesize = ntohl(net_filesize);

                std::filesystem::path file_path_obj = root / filename;
                if (file_path_obj.has_parent_path()) {
                  std::filesystem::create_directories(file_path_obj.parent_path());
                }

                std::ofstream outfile(file_path_obj, std::ios::binary);
                char fbuf[CHUNK_SIZE];
                uint32_t received = 0;
                while (received < filesize) {
                    size_t to_read = std::min((uint64_t)CHUNK_SIZE, (uint64_t)(filesize - received));
                    int bytes = recv(clientSocket, fbuf, to_read, 0);
                    if (bytes <= 0) break;
                    outfile.write(fbuf, bytes);
                    received += bytes;
                }
                std::cout << "  > Saved: " << filename << std::endl;
              }
          } else {
              log_info("Nothing to sync.");
          }

          std::filesystem::path gilma_path = root / ".gilma";
          if (std::filesystem::exists(gilma_path)) {
              registry_map[project_name] = hasher(gilma_path.string());
              std::ofstream reg_out("registry.gil");
              for (const auto& pair : registry_map) {
                  reg_out << pair.first << " : " << pair.second << std::endl;
              }
          }
          log_server("Session Complete.");
      } 
      
      // ==========================================
      // MODE 2: VANGIKO (Pull)
      // ==========================================
      else if (mode == 2) {
          log_action("Client Pulling (Vangiko)");

          std::string project_list = "";
          for (const auto& pair : registry_map) {
              project_list += pair.first + "\n";
          }
          
          uint32_t list_len = project_list.size();
          uint32_t net_list_len = htonl(list_len);
          send(clientSocket, &net_list_len, 4, 0);
          send(clientSocket, project_list.c_str(), list_len, 0);

          uint32_t net_proj_len;
          if (recv(clientSocket, &net_proj_len, 4, 0) <= 0) { close(clientSocket); continue; }
          uint32_t proj_len = ntohl(net_proj_len);
          std::vector<char> proj_buf(proj_len + 1);
          recv(clientSocket, proj_buf.data(), proj_len, 0);
          proj_buf[proj_len] = '\0';
          std::string selected_project(proj_buf.data());

          log_info("Sending project: " + selected_project);

          std::filesystem::path root = "server_storage";
          root /= selected_project;

          if (!std::filesystem::exists(root)) {
              uint32_t zero = 0;
              send(clientSocket, &zero, 4, 0);
              close(clientSocket); 
              continue;
          }

          std::vector<std::string> all_files;
          for (const auto &entry : std::filesystem::recursive_directory_iterator(root)) {
              if (std::filesystem::is_regular_file(entry)) {
                  all_files.push_back(std::filesystem::relative(entry.path(), root).string());
              }
          }

          uint32_t count = all_files.size();
          uint32_t net_count = htonl(count);
          send(clientSocket, &net_count, 4, 0);

          for (const auto& filename : all_files) {
              std::filesystem::path full_path = root / filename;
              std::ifstream infile(full_path, std::ios::binary);
              
              infile.seekg(0, std::ios::end);
              uint32_t filesize = infile.tellg();
              infile.seekg(0, std::ios::beg);

              uint32_t name_len = filename.size();
              uint32_t net_name_len = htonl(name_len);
              send(clientSocket, &net_name_len, 4, 0);
              send(clientSocket, filename.c_str(), name_len, 0);

              uint32_t net_filesize = htonl(filesize);
              send(clientSocket, &net_filesize, 4, 0);

              char fbuf[CHUNK_SIZE];
              while (infile.read(fbuf, sizeof(fbuf)) || infile.gcount() > 0) {
                  if (infile.gcount() > 0) {
                      send(clientSocket, fbuf, infile.gcount(), 0);
                  }
                  if (!infile) break;
              }
          }
          log_server("Session Complete.");
      }

      close(clientSocket);
  } // END WHILE(TRUE)

  close(serverSocket);
  return 0;
}
