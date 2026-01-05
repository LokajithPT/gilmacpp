#ifndef STORAGE_H
#define STORAGE_H

#include <string>
#include <map>
#include <vector>
#include <filesystem>

#include "Socket.h" // For send/recv file
#include "Utils.h" // For hashing

namespace fs = std::filesystem;

class Storage {
public:
    Storage(const std::string& base_dir = "server_storage");

    // Initializes project directory and loads its .gilma
    void init_project_storage(const std::string& project_name);

    // Check if a chunk object exists
    bool has_object(const std::string& object_hash);

    // Save a raw chunk (bytes) directly. Returns true on success.
    bool save_chunk(const std::string& object_hash, const std::vector<char>& data);

    // Reconstruct a file from a list of chunk hashes
    bool reconstruct_file(const std::string& project_name, const std::string& filename, const std::vector<std::string>& chunk_hashes);

    // Retrieve a file from the object store and send it
    bool send_object(int client_socket, const std::string& object_hash);

    // Load the manifest for a given project from HEAD
    std::map<std::string, std::string> load_project_manifest(const std::string& project_name);

    // Save a new manifest for a project
    void save_project_manifest(const std::string& project_name, const std::map<std::string, std::string>& manifest_data);

    // Get the base directory for a project
    fs::path get_project_root_path(const std::string& project_name) const;

    // Helper to get object path given its hash
    fs::path get_object_path(const std::string& object_hash) const;

private:
    fs::path base_storage_path; // e.g., "server_storage"
    fs::path objects_path;      // e.g., "server_storage/objects"
    fs::path projects_path;     // e.g., "server_storage/projects"
};

#endif