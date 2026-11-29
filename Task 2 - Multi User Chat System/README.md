# Task 2 - Multi-User Chat System

## Overview
A TCP-based multi-user chat system implemented in C++ that supports up to 60 simultaneous clients.

## Features
- Multi-user communication
- Message broadcasting
- Default usernames
- Username modification and validation
- Connected users list
- Join and leave notifications
- Client disconnection
- Concurrent sending and receiving

## Technologies
- C++17
- TCP sockets
- Winsock
- Visual Studio
- Python for automated testing

## How to Run
1. Open Chatserver.slnx in Visual Studio.
2. Build the solution.
3. Run Chatserver on port 6000.
4. Run one or more instances of ChatClient.

## Supported Commands
- `/nick NAME` - Change username.
- `/who` - List connected users.
- `/quit` - Disconnect from the server.

## Automated Testing
Start a fresh server on port 6000 without manually connected clients.

Run the following command from the project directory:

`py test_chat.py 127.0.0.1 6000`

## Test Results
- Windows compilation: Successful
- Manual testing: Successful
- Automated testing: 14/14 checks passed on the original project
- Submission copy compilation: Successful
- Linux testing: Not yet verified