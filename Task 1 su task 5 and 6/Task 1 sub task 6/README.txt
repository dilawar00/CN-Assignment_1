Task 6: TCP echo server and client (Lab manual Section 6, Tutorial 4)
====================================================================

What this task is
-----------------
An echo server returns every byte it receives. A client reads lines from the
keyboard, sends each line, and shows the reply. This is the first program where
the server both reads AND writes on one connection.

Files
-----
net.hpp         The portable socket layer (from Task 5).
echo_server.cpp Iterative echo server (one client at a time).
echo_client.cpp Sends each typed line and prints the echo.

How it works
------------
Server: tcp_listen -> accept -> loop { recv_some; send_all the same bytes } until
recv_some returns 0 (the client closed). Then it waits for the next client.
Client: tcp_connect -> for each line typed, send_all the line, then recv_all the
same number of bytes back and print "Echo: <line>".

It is "iterative": it serves one client at a time. A second client waits until
the first one leaves. (Task 9 uses threads and Task 10 uses select() to serve
many clients at once.)

Build
-----
Linux:          g++ -std=c++17 -Wall -Wextra -o echo_server echo_server.cpp
                g++ -std=c++17 -Wall -Wextra -o echo_client echo_client.cpp
Windows MinGW:  g++ -std=c++17 -o echo_server.exe echo_server.cpp -lws2_32
                g++ -std=c++17 -o echo_client.exe echo_client.cpp -lws2_32
Windows MSVC:   cl /std:c++17 /EHsc echo_server.cpp
(Visual Studio: set Additional Include Directories to the folder with net.hpp.)

Test
----
1. Terminal 1:  ./echo_server 5000
2. Terminal 2:  ./echo_client 127.0.0.1 5000
3. Type "hello" and press Enter. The client shows "Echo: hello".
4. The server shows the client address and "connected" / "disconnected".
5. Stop the client (Ctrl+D on Linux, Ctrl+Z then Enter on Windows).
6. You can also test the server with:  nc 127.0.0.1 5000   (Windows: ncat ...)

See test_results.txt for the outputs.
