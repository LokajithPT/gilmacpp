# Project: File Synchronization Tool (Client-Server)

## Current Achievements:

*   **File Hashing**: Successfully implemented SHA-256 file hashing using OpenSSL's EVP interface.
*   **Basic Client-Server Communication**:
    *   Client (`sender/send.cpp`): Can connect to a server, generate a file manifest (filename:hash), save it locally to `.gilma`, and send it.
    *   Server (`recver/recv.cpp`): Can listen for connections, receive a manifest, parse it, compare it with its local `.gilma`, determine which files have changed/are new, send a list of requested files back to the client, and receive/save those files to disk.
*   **Directory Traversal**: Implemented recursive directory listing using `std::filesystem` on the client.
*   **Robust Network Communication**: Implemented size-prefixing for reliable transfer of manifests and file content.
*   **File Transfer**: Client can upload specific files requested by the server, and the server can receive and save them, recreating directory structures as needed.

## Next Steps (TODO List):

1.  [pending] Client: Send a "Project Name" (e.g., as the very first message).
2.  [pending] Server: Receive the "Project Name" and use it to determine the storage location.
3.  [pending] Server: Create a `server_storage/<project_name>` directory structure for each project.
4.  [pending] Server: Store the project's `.gilma` file within its specific `server_storage/<project_name>/` directory.
5.  [pending] Server: Implement `registry.gil` to map project names to their manifest states (or just to indicate project existence).
6.  [pending] Server: Update `registry.gil` after a successful sync to reflect the latest project state.