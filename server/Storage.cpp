#include "Storage.h"
#include "Utils.h"
#include "Socket.h"
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

Storage::Storage(const std::string& base_dir) 
    : base_storage_path(base_dir) {
    objects_path = base_storage_path / "objects";
    projects_path = base_storage_path / "projects";

    fs::create_directories(objects_path);
    fs::create_directories(projects_path);
    Utils::log_info("Storage initialized.");
}

void Storage::init_project_storage(const std::string& project_name) {
    fs::create_directories(get_project_root_path(project_name));
}

fs::path Storage::get_project_root_path(const std::string& project_name) const {
    return projects_path / project_name;
}

fs::path Storage::get_object_path(const std::string& object_hash) const {
    return objects_path / object_hash;
}

bool Storage::has_object(const std::string& object_hash) {
    return fs::exists(get_object_path(object_hash));
}

bool Storage::save_chunk(const std::string& object_hash, const std::vector<char>& data) {
    fs::path obj_path = get_object_path(object_hash);
    if (fs::exists(obj_path)) return true; // Deduplication magic!

    std::ofstream outfile(obj_path, std::ios::binary);
    if (!outfile) {
        Utils::log_error("Failed to write object: " + object_hash);
        return false;
    }
    outfile.write(data.data(), data.size());
    return true;
}

bool Storage::reconstruct_file(const std::string& project_name, const std::string& filename, const std::vector<std::string>& chunk_hashes) {
    fs::path file_path = get_project_root_path(project_name) / filename;
    
    // Ensure directories exist
    if (file_path.has_parent_path()) {
        fs::create_directories(file_path.parent_path());
    }

    std::ofstream outfile(file_path, std::ios::binary);
    if (!outfile) {
        Utils::log_error("Failed to open file for reconstruction: " + filename);
        return false;
    }

    for (const auto& hash : chunk_hashes) {
        fs::path chunk_path = get_object_path(hash);
        std::ifstream chunk_in(chunk_path, std::ios::binary);
        if (!chunk_in) {
            Utils::log_error("Missing chunk " + hash + " for file " + filename);
            return false;
        }
        outfile << chunk_in.rdbuf();
    }
    Utils::log_success("Reconstructed: " + filename);
    return true;
}

bool Storage::send_object(int client_socket, const std::string& object_hash) {
    fs::path obj_path = get_object_path(object_hash);
    
    if (!fs::exists(obj_path)) {
        Utils::log_error("Object not found: " + object_hash);
        return false;
    }

    if (!Socket::send_file(client_socket, obj_path.string())) {
        Utils::log_error("Failed to send object: " + object_hash);
        return false;
    }
    return true;
}

std::map<std::string, std::string> Storage::load_project_manifest(const std::string& project_name) {
    std::map<std::string, std::string> manifest;
    fs::path manifest_path = get_project_root_path(project_name) / ".gilma";

    std::ifstream infile(manifest_path);
    if (infile) {
        std::string line;
        while (std::getline(infile, line)) {
            size_t delimiter_pos = line.find(" : ");
            if (delimiter_pos != std::string::npos) {
                manifest[line.substr(0, delimiter_pos)] = line.substr(delimiter_pos + 3);
            }
        }
    }
    return manifest;
}

void Storage::save_project_manifest(const std::string& project_name, const std::map<std::string, std::string>& manifest_data) {
    fs::path manifest_path = get_project_root_path(project_name) / ".gilma";
    std::ofstream outfile(manifest_path);
    if (outfile) {
        for (const auto& entry : manifest_data) {
            outfile << entry.first << " : " << entry.second << std::endl;
        }
    }
}
