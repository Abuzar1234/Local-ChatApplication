# Chat Application (C Backend + Python Frontend)

This project is a chat application that allows multiple clients to communicate with each other over the same local network.  
It uses C for the backend server and Python for the frontend client interface.  

Communication is handled through sockets, and multithreading is used to support multiple users simultaneously.

---

##  Features
- Real-time chat between multiple clients on the same network.
- C backend server to handle client connections and message broadcasting.
- Python frontend client for user interaction.
- Supports multiple clients using threading.
- Lightweight and runs on any machine with C and Python installed.

---

##  Tech Stack
- C→ Server-side (socket programming + threading).
- Python → Client-side (socket + simple UI/CLI).
- Sockets → Network communication.
- POSIX Threads** (C) / `threading` module (Python) → Concurrency.

---

## Project Structure
├── server.c # Backend server (C)
├── client.py # Frontend client (Python)
├── README.md # Documentation

## How to Run

### 1Start the Server
Compile and run the server in C:
```bash
gcc server.c -o server -lpthread
./server
