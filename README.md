# Computer Networks – Network Programming Assignment

## Overview

This repository contains the practical work completed for the **Computer Networks** course assignment. The assignment focuses on network programming using C++, socket communication, client-server architecture, message framing, multithreading, and the development of a multi-user chat system.

The practical implementations were developed and tested on **Windows using MinGW/G++**, with networking functionality implemented using Winsock.

The repository includes source code, screenshots of program execution, server/client implementations, web server resources, and the lab report documenting the procedures and results.

---

## Assignment Objectives

The assignment consists of the following tasks:

| Task | Description | Marks |
|---|---|---:|
| Task 1 | Run the provided examples of various C++ servers and clients, and save screenshots of their outputs. | 4 |
| Task 2 | Attempt the assignment related to the multi-chat system. | 5 |
| Task 3 | Upload the assignment code and report to a public GitHub repository. | 1 |
| Bonus | Develop a script or code capable of crashing the provided daytime or web server. | Bonus |

---

## Technologies and Tools

- **Programming Language:** C++
- **Compiler:** MinGW / G++
- **Operating System:** Windows
- **Networking API:** Winsock
- **IDE / Editor:** Visual Studio Code
- **Version Control:** Git
- **Repository Hosting:** GitHub
- **Network Testing Tools:** Ncat, curl, web browser
- **Concurrency:** C++ Threads
- **Web Protocol:** HTTP

---

# Task 1 – Server and Client Programming

**Marks: 4**

Various server and client examples were implemented, compiled, executed, and tested. Screenshots were captured to document successful execution, communication, and testing results.

## 1. Compiler Setup and Hello World

The C++ compiler was configured and tested to ensure that the environment was ready for network programming.

A simple C++ program was compiled and executed successfully to verify the compiler installation and working environment.

## 2. Daytime Server and Client

A Daytime Server and Client were implemented to demonstrate basic TCP client-server communication.

The server provides a daytime response to connected clients. The client establishes a connection with the server and receives the response.

**Features demonstrated:**

- TCP socket creation
- Server initialization
- Client connection
- Data transmission and reception
- Localhost communication
- Connection refusal testing

## 3. Portable Socket Layer

A portable socket layer was developed to simplify socket-related operations and improve code reusability.

The implementation includes common networking functions used by server and client programs, allowing networking code to be written in a more organized manner.

## 4. TCP Echo Server and Client

A TCP Echo Server and Client were implemented to demonstrate bidirectional communication.

The client sends a message to the server, and the server returns the received message to the client.

**Testing included:**

- Sending and receiving messages
- Echo response verification
- Multiple connection tests
- Client disconnection and reconnection
- Testing through Ncat

## 5. Simple Web Server

A simple HTTP web server was implemented using C++ sockets.

The server provides web resources from a local directory and allows clients to access HTML and CSS files through a web browser or command-line tools.

**Testing included:**

- Accessing the homepage
- Accessing the About page
- Serving CSS resources
- HTTP GET requests
- HTTP HEAD requests
- HTTP 404 Not Found response
- HTTP 405 Method Not Allowed response
- Invalid request handling
- Path traversal security testing
- Manual HTTP request testing using Ncat
- Idle client timeout testing

## 6. Message Framing

Message framing was implemented to ensure that messages transmitted over TCP could be identified and received correctly.

The implementation uses a **4-byte length prefix** before the message data. This allows the receiver to determine the message size before reading the complete message.

**Concepts demonstrated:**

- TCP stream communication
- Message boundaries
- Length-prefix framing
- Network byte order
- Sending complete messages
- Receiving complete messages

## 7. One Thread for Each Client

A multithreaded TCP server was implemented to handle multiple clients concurrently.

A separate thread is created to handle each connected client, allowing the server to serve multiple clients without waiting for one client to finish before accepting or handling others.

**Testing included:**

- Connecting the first client
- Connecting the second client simultaneously
- Handling both clients independently
- Sending and receiving echo messages
- Monitoring active clients
- Testing concurrent client connections

## 8. Multithreaded Web Server

The simple web server was modified to support multithreaded client handling.

Each client request is handled independently using a separate thread. This allows the server to process browser requests while another client connection is being handled.

**Testing included:**

- Server compilation and execution
- Browser access
- Multiple HTTP requests
- Concurrent request handling
- Idle client timeout
- Browser access while another client was idle
- Server request logging

---

# Task 2 – Multi-User Chat System

**Marks: 5**

A multi-user chat system was implemented using C++ socket programming.

The system consists of a chat server and chat clients. Multiple clients can connect to the server and communicate through the server.

## Components

### Chat Server

The chat server manages client connections and facilitates communication between connected users.

### Chat Client

The chat client allows users to connect to the server and participate in the chat system.

## Concepts Demonstrated

- TCP socket communication
- Client-server architecture
- Multiple client connections
- Network message transmission
- Concurrent communication
- Server-client interaction

## Source Files

| File | Description |
|---|---|
| `chat_server.cpp` | Chat server implementation |
| `chat_client.cpp` | Chat client implementation |
| `net.hpp` | Networking helper functions |

---

# Task 3 – GitHub Repository

**Marks: 1**

The assignment code, screenshots, supporting files, and lab report are uploaded to a public GitHub repository.

The repository provides access to the source code and documentation for review, verification, and future reference.

**Repository:** [Network-Programming](https://github.com/MuhammadSahilKhan/Network-Programming)

---

# Bonus Task

The assignment also includes a bonus requirement to develop a script or code capable of crashing the provided Daytime Server or Web Server.

**Status:** To be documented separately if implemented.

---

# Repository Structure

```text
Network-Programming/
│
├── Task 2 Multi user chat system/
│   ├── chat_server.cpp
│   ├── chat_client.cpp
│   ├── net.hpp
│   └── .vscode/
│
├── Tutorial 4/
│   └── Screenshots
│
├── Tutorial 5/
│   └── Screenshots
│
├── Tutorial 6/
│   └── Screenshots
│
├── Tutorial 8.1/
│   └── Screenshots
│
├── Tutorial 8.2/
│   └── Screenshots
│
├── www/
│   ├── index.html
│   ├── about.html
│   └── style.css
│
├── compiler_test.cpp
├── echo_client.cpp
├── echo_server.cpp
├── frame_client.cpp
├── frame_server.cpp
├── net.hpp
├── thread_server.cpp
├── web_server.cpp
│
└── Network Programming Lab Report.pdf
```

---

# Compilation

The programs were compiled using G++ with C++17 support.

For Windows networking programs, the Winsock library was linked using `-lws2_32`.

### General Compilation Example

```bash
g++ -std=c++17 -Wall -Wextra -o program.exe program.cpp -lws2_32
```

For programs using multithreading:

```bash
g++ -std=c++17 -Wall -Wextra -o program.exe program.cpp -lws2_32
```

---

# Testing and Verification

The implementations were tested using different methods, including:

- Localhost connections
- Client-server communication
- Browser-based HTTP requests
- Command-line HTTP testing using curl
- Manual HTTP requests using Ncat
- Multiple simultaneous client connections
- Server connection and disconnection testing
- Invalid request testing
- HTTP response verification
- Timeout testing
- Screenshot documentation

Screenshots of compilation, execution, client-server communication, and testing results are included in the respective tutorial folders.

---

# Lab Report

A detailed lab report is included in the repository. It documents the objectives, procedures, compilation commands, testing, results, and screenshots for the completed practical tutorials.

---

# Conclusion

This assignment provided practical experience in C++ network programming and client-server communication. Through the implementation and testing of various servers and clients, the concepts of TCP sockets, HTTP communication, message framing, concurrent client handling, and multithreading were explored.

The multi-user chat system further demonstrated the use of socket communication for interaction between multiple clients through a server.

The assignment strengthened practical understanding of networking concepts, server development, client communication, testing, and version control using Git and GitHub.

---

**Course:** Computer Networks  
**Assignment:** Network Programming  
**Programming Language:** C++  
**Platform:** Windows / MinGW (G++)  
**Repository:** GitHub – Network-Programming
