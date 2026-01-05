#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <map>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <filesystem>

#include "Utils.h"
#include "Socket.h"
#include "Storage.h"

namespace fs = std::filesystem;

// Main server logic will be here, using the Storage class
void handle_client(int clientSocket, Storage& storage_manager, std::map<std::string, std::string>& registry_map);

int main() {
    // 1. Server Socket Setup
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (struct sockaddr *)&serverAddress, sizeof(serverAddress)) < 0) {
        Utils::log_error("Failed to bind to port 8080.");
        return 1;
    }
    listen(serverSocket, 5);
    Utils::log_step("Server listening on port 8080...");

    // 2. Initialize Storage Manager & Load Global Registry
    Storage storage_manager("server_storage");
    std::map<std::string, std::string> registry_map;

    std::ifstream registry_file("registry.gil");
    if (registry_file) {
        std::string reg_line;
        while (std::getline(registry_file, reg_line)) {
            size_t delimiter_pos = reg_line.find(" : ");
            if (delimiter_pos != std::string::npos) {
                registry_map[reg_line.substr(0, delimiter_pos)] = reg_line.substr(delimiter_pos + 3);
            }
        }
        Utils::log_info("Loaded " + std::to_string(registry_map.size()) + " projects from registry.gil.");
    } else {
        Utils::log_warn("registry.gil not found. Starting with empty project registry.");
    }

    // 3. Main Server Loop
    while (true) {
        sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);
        int clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientAddrLen);
        
        if (clientSocket < 0) {
            Utils::log_error("Failed to accept connection.");
            continue; // Try again
        }

        Utils::log_info("New connection accepted.");
        handle_client(clientSocket, storage_manager, registry_map);
        close(clientSocket);
        Utils::log_info("Client disconnected. Waiting for next connection...");
    }

    close(serverSocket);
    return 0;
}

// Handles a single client connection based on the mode (Push/Pull)
void handle_client(int clientSocket, Storage& storage_manager, std::map<std::string, std::string>& registry_map) {
    uint8_t mode;
    if (!Socket::recv_all(clientSocket, &mode, 1)) {
        Utils::log_error("Failed to receive mode byte.");
        return;
    }

    if (mode == 1) { // VECHUKO (Push)
        std::string project_name;
        if (!Socket::recv_string(clientSocket, project_name)) { Utils::log_error("Failed to receive project name."); return; }
        Utils::log_action("Client Pushing: " + project_name);
        storage_manager.init_project_storage(project_name); // Ensure project dir exists

        // 1. Receive Manifest (filename : full_file_hash)
        std::string manifest_str;
        if (!Socket::recv_string(clientSocket, manifest_str)) { Utils::log_error("Failed to receive manifest."); return; }
        
        std::map<std::string, std::string> client_manifest;
        std::stringstream ss(manifest_str);
        std::string line;
        while (std::getline(ss, line)) {
            size_t delimiter_pos = line.find(" : ");
            if (delimiter_pos != std::string::npos) {
                client_manifest[line.substr(0, delimiter_pos)] = line.substr(delimiter_pos + 3);
            }
        }

        // 2. Compare Manifests to determine files needing update
        std::map<std::string, std::string> server_local_manifest = storage_manager.load_project_manifest(project_name);
        std::vector<std::string> files_needing_update; // list of filenames
        for (const auto &pair : client_manifest) {
            if (server_local_manifest.find(pair.first) == server_local_manifest.end() || 
                server_local_manifest.at(pair.first) != pair.second) {
                files_needing_update.push_back(pair.first);
            }
        }

        // 3. Send requested file count and list
        if (!Socket::send_uint32(clientSocket, files_needing_update.size())) return;

        std::string requested_files_list_str = "";
        for (const auto &filename : files_needing_update) {
            requested_files_list_str += filename + "\n";
        }
        if (!Socket::send_string(clientSocket, requested_files_list_str)) return;

        // 4. Receive and process files (chunk-level negotiation)
        std::map<std::string, std::vector<std::string>> new_project_manifest_chunks; // filename -> [chunk_hash1, chunk_hash2]

        for (const auto& filename : files_needing_update) {
            Utils::log_info("Processing file: " + filename);
            std::vector<std::string> received_chunk_hashes; // Client's hashes for this file

            // a. Receive chunk count and all chunk hashes from client
            uint32_t num_chunks;
            if (!Socket::recv_uint32(clientSocket, num_chunks)) return;
            for(uint32_t i = 0; i < num_chunks; ++i) {
                std::string chunk_hash;
                if (!Socket::recv_string(clientSocket, chunk_hash)) return;
                received_chunk_hashes.push_back(chunk_hash);
            }
            
            // b. Generate request mask (which chunks server needs)
            std::vector<char> request_mask(num_chunks);
            uint32_t missing_chunks_count = 0;
            for(uint32_t i = 0; i < num_chunks; ++i) {
                if (!storage_manager.has_object(received_chunk_hashes[i])) {
                    request_mask[i] = '1';
                    missing_chunks_count++;
                } else {
                    request_mask[i] = '0';
                }
            }
            // c. Send request mask to client
            if (!Socket::send_all(clientSocket, request_mask.data(), num_chunks)) return;
            
            Utils::log_info("File " + filename + ": " + std::to_string(missing_chunks_count) + "/" + std::to_string(num_chunks) + " chunks needed.");

            // d. Receive missing chunks
            for(uint32_t i = 0; i < num_chunks; ++i) {
                if (request_mask[i] == '1') {
                    uint32_t chunk_size;
                    if (!Socket::recv_uint32(clientSocket, chunk_size)) return;
                    std::vector<char> chunk_data(chunk_size);
                    if (!Socket::recv_all(clientSocket, chunk_data.data(), chunk_size)) return;
                    if (!storage_manager.save_chunk(received_chunk_hashes[i], chunk_data)) return;
                }
            }
            // Update manifest to store chunk hashes, not full file hash
            new_project_manifest_chunks[filename] = received_chunk_hashes; 
            Utils::log_success("Processed all chunks for: " + filename);
            
            // Reconstruct file from chunks into project directory
            if (!storage_manager.reconstruct_file(project_name, filename, received_chunk_hashes)) {
                Utils::log_error("Failed to reconstruct file: " + filename);
                return;
            }
        } // End for (files_needing_update)

        // 5. Update project manifest (.gilma) and registry.gil
        std::map<std::string, std::string> final_manifest_full_hashes;
        for (const auto& file_entry : client_manifest) { // Keep original full file hashes
            std::string filename = file_entry.first;
            std::string full_hash = file_entry.second;
            final_manifest_full_hashes[filename] = full_hash;
        }

        storage_manager.save_project_manifest(project_name, final_manifest_full_hashes); 
        
        std::string current_gilma_hash = Utils::calculate_hash(storage_manager.get_project_root_path(project_name) / ".gilma");
        registry_map[project_name] = current_gilma_hash;
        std::ofstream reg_out("registry.gil");
        if(reg_out) {
            for (const auto& entry : registry_map) { reg_out << entry.first << " : " << entry.second << std::endl; }
        }
        Utils::log_server("Vechuko complete for " + project_name);

    } else if (mode == 2) { // VANGIKO (Pull)
        Utils::log_action("Client Pulling (Vangiko)");

        std::string project_list_str = "";
        for (const auto& pair : registry_map) { project_list_str += pair.first + "\n"; }
        if (!Socket::send_string(clientSocket, project_list_str)) return;

        std::string selected_project;
        if (!Socket::recv_string(clientSocket, selected_project)) return;

        Utils::log_info("Client wants to pull: " + selected_project);

        std::map<std::string, std::string> project_manifest = storage_manager.load_project_manifest(selected_project);
        
        // Count of files to send
        if (!Socket::send_uint32(clientSocket, project_manifest.size())) return;

        for (const auto& entry : project_manifest) {
            std::string filename = entry.first;
            std::string object_hash_of_full_file = entry.second; // This is the full file hash from .gilma

            // For now, send the full file from object storage, not chunks
            if (!Socket::send_string(clientSocket, filename)) return;
            // The client expects filesize, then file content
            std::filesystem::path obj_path = storage_manager.get_object_path(object_hash_of_full_file);
            
            // We need to send file size separately because Socket::send_file sends size internally
            // This is a protocol mismatch. Client expects send_string for filename, uint32 for size, then data.
            // Socket::send_file sends uint32 size + data.
            // Let's manually get size and send it first.

            uint32_t filesize = 0;
            if (fs::exists(obj_path)) {
                filesize = fs::file_size(obj_path);
            } else {
                Utils::log_error("Object missing for pull: " + object_hash_of_full_file);
                // What to send if object is missing? Send 0 size, client must handle.
                if (!Socket::send_uint32(clientSocket, 0)) return; 
                continue;
            }
            
            if (!Socket::send_uint32(clientSocket, filesize)) return; // Send filesize explicitly
            if (!Socket::send_file(clientSocket, obj_path.string())) return; // Send content
        }
        Utils::log_server("Vangiko complete for " + selected_project);
    }
}
