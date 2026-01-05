# ⚡ GilmaSync
> **Blazing fast, raw C++ file synchronization system.**  
> *Built from scratch. No heavy frameworks. Just pure sockets and logic.*

![C++](https://img.shields.io/badge/Language-C++17-blue.svg)
![Build](https://img.shields.io/badge/Build-Passing-brightgreen.svg)
![License](https://img.shields.io/badge/License-MIT-orange.svg)
![Dependencies](https://img.shields.io/badge/Dependencies-OpenSSL-red.svg)

---

## 📖 About The Project

**GilmaSync** is a lightweight, high-performance file synchronization tool designed to keep multiple projects in sync between a client and a central server. Unlike dumb file copiers, GilmaSync is **smart**:

1.  **Hash-Based Integrity**: Calculates SHA-256 hashes of every file.
2.  **Differential Sync**: Only transfers files that have actually changed or are new.
3.  **Multi-Project Architecture**: Supports syncing unlimited distinct projects to a single server instance using a centralized `registry.gil`.

It uses a custom handshake protocol over raw TCP sockets to ensure efficient data transport.

---

## ⚙️ Architecture

```mermaid
graph LR
    A[Client] -- 1. Project Name --> B((Server))
    A -- 2. Manifest (.gilma) --> B
    B -- 3. Request Diff --> A
    A -- 4. Upload Files --> B
    B -- 5. Update Registry --> C[registry.gil]
```

### The `.gilma` Protocol
Every project maintains a local manifest file named `.gilma`. This file acts as the "source of truth," containing a mapping of `Filename : SHA256_Hash`.

*   **Client**: Scans directory -> Hashes files -> Generates `.gilma` -> Sends to Server.
*   **Server**: Compares Client's `.gilma` vs Server's local `.gilma`.
*   **Result**: Zero redundant transfers.

---

## 🚀 Getting Started

### Prerequisites

You need a C++ compiler supporting C++17 and the OpenSSL development libraries.

*   **Debian/Ubuntu:**
    ```bash
    sudo apt install build-essential libssl-dev
    ```

### 🛠️ Compilation

We have split the project into `sender` (Client) and `recver` (Server).

**1. Compile the Server**
```bash
cd recver
g++ recv.cpp -o run -lssl -lcrypto -std=c++17
```

**2. Compile the Client**
```bash
cd sender
g++ send.cpp -o run -lssl -lcrypto -std=c++17
```

---

## 🎮 Usage

### 1. Start the Server
The server listens on port `8080`. It will automatically create a `server_storage/` directory to keep your projects organized.

```bash
cd recver
./run
```
> *Server Output:* `Server listening on port 8080...`

### 2. Run the Client
You can sync any directory to any project name.

**Syntax:**
```bash
./run <project_name> <directory_to_sync>
```

**Example:**
Sync the current directory (`.`) to a project named `my_cool_app`:
```bash
cd sender
./run my_cool_app .
```

---

## 📂 Project Structure

```text
filetrans/
├── recver/                 # Server Side
│   ├── recv.cpp            # Main Server Logic
│   ├── registry.gil        # Global Project Index
│   └── server_storage/     # Cloud Storage
│       └── my_cool_app/    # Synced Project Data
│           ├── .gilma
│           └── ...
├── sender/                 # Client Side
│   ├── send.cpp            # Main Client Logic
│   ├── funs.h              # Hashing Helpers
│   └── .gilma              # Local Manifest
└── README.md
```

---

## 🧠 Technical Highlights

*   **Custom Parsing**: No JSON libraries. Custom string parsing for maximum control and speed.
*   **Raw Sockets**: Direct `send()` and `recv()` syscalls using the Linux API.
*   **OpenSSL EVP**: Uses the modern Envelope interface for SHA-256 hashing.
*   **std::filesystem**: robust directory traversal and creation.

---

## 🔮 Future Roadmap

- [ ] Multi-threaded file transfer for large files.
- [ ] Compression (zlib) before transfer.
- [ ] Two-way sync (Server pushes changes back to Client).
- [ ] Authentication / Password protection.

---

*Made with ❤️ and C++*
