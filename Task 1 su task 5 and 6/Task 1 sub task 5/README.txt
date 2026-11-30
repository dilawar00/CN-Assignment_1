Task 5: Portable socket layer (Lab manual Section 5, Tutorial 3)
===============================================================

What this task is
-----------------
Section 5 builds net.hpp, a small header that hides every Windows/Linux
difference behind one set of names. It then rewrites the Tutorial 1 and 2
daytime programs with net.hpp to show how much shorter and safer they become.

Files
-----
net.hpp             The portable socket layer (used by Tasks 5 to 10).
daytime_server2.cpp The daytime server again, now with net.hpp (manual 5.5).
daytime_client2.cpp The daytime client again, now with net.hpp (manual 5.5).

What net.hpp gives you
----------------------
- net::Runtime   RAII. Starts Winsock on Windows (WSAStartup/WSACleanup);
                 ignores SIGPIPE on Linux.
- net::Socket    RAII handle. Closes the socket in its destructor, so a socket
                 cannot leak, even when an exception is thrown.
- net::tcp_listen(port)        socket + bind + listen in one call.
- net::tcp_connect(host, port) getaddrinfo + socket + connect, tries each address.
- net::send_all / recv_all     loop until all bytes are sent / received.
- net::recv_some               one recv().
- net::peer_name / local_time  address-to-text, and a safe localtime on both systems.
- net::error_text(code)        a readable message instead of an error number.

What changed from Tutorials 1 and 2
-----------------------------------
                         Tutorials 1 and 2        With net.hpp (this task)
#ifdef lines per program About 25                 None
Winsock start/clean-up   By hand                  net::Runtime
Close the socket         By hand (can leak)        Automatic in the destructor
Make a listening socket  5 calls + 4 error tests  net::tcp_listen(port)
Connect to a server      A loop over addresses    net::tcp_connect(host, port)
Error message            A number (111 / 10061)   A text ("connect: Connection refused")

Note: daytime_server2 uses net::local_time, which is correct on Linux and
Windows. The raw Tutorial 1 server in "Task 1 subtask 1,2,3 and 4" prints the
wrong time on Linux (Jan 1900) because of a localtime bug; this version fixes it.

Build
-----
Linux:          g++ -std=c++17 -Wall -Wextra -o daytime_server2 daytime_server2.cpp
                g++ -std=c++17 -Wall -Wextra -o daytime_client2 daytime_client2.cpp
Windows MinGW:  g++ -std=c++17 -o daytime_server2.exe daytime_server2.cpp -lws2_32
                g++ -std=c++17 -o daytime_client2.exe daytime_client2.cpp -lws2_32
Windows MSVC:   cl /std:c++17 /EHsc daytime_server2.cpp
(Visual Studio: set Additional Include Directories to the folder with net.hpp.)

Test
----
1. Terminal 1:  ./daytime_server2 1313
2. Terminal 2:  ./daytime_client2 127.0.0.1 1313
3. The client prints the current date and time, then exits.
4. You can also test the server with:  nc 127.0.0.1 1313   (Windows: ncat ...)
5. Stop the server and run the client again. It prints a readable error:
   "Error: connect: Connection refused"  (not a raw number).

See test_results.txt for the outputs.
