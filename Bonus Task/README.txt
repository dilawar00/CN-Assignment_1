Bonus: a script that crashes (denies service to) the provided server
====================================================================

Short answer
------------
crash_webserver.py performs a Slowloris attack that takes the provided
web_server.cpp completely offline with a SINGLE connection. While the attack
runs, the server answers no one; a normal browser request gets no reply at all.

Files
-----
crash_webserver.py    The attack (Slowloris) against the web server. THIS IS THE ANSWER.
crash_daytime.py      An attack that was TRIED against the daytime server but FAILS
                      (the daytime server is robust). Kept to document the finding.
web_server_linux.cpp  A Linux build of the PROVIDED web server, used to test the attack
                      (see "Testing on Linux" below). The vulnerable code is unchanged.
www/index.html        A page to serve.
results.txt           The captured output of the tests.

Why the web server can be taken down (the vulnerability)
--------------------------------------------------------
The provided web server is single-threaded and ITERATIVE. main() does:

    for (;;) {
        accept();                 // take ONE client
        handle_client();          // serve it to the end
    }                             // only THEN loop back to accept()

handle_client() reads the request head one byte at a time, and resets a
5-second timeout on every byte:

    while (head.size() < MAX_HEAD) {
        if (!wait_readable(s, 5000)) return false;   // wait up to 5 s PER BYTE
        recv_some(s, &ch, 1);                        // read ONE byte
        if (head ends with "\r\n\r\n") return true;  // request is complete
    }

So a client that sends one byte every few seconds (less than 5 s), and never
sends the terminating blank line, keeps handle_client() running forever. Since
the server is iterative, that one slow client holds the one and only server
thread. accept() is never called again. Every other client is frozen out.

One connection = whole server down. This is a permanent denial of service, not
a 5-second stall. It needs almost no bandwidth (a few bytes per minute).

How the script does it
----------------------
1. Connect and send a valid start of a request:  "GET / HTTP/1.0\r\n"
2. Never send the blank line that ends the head.
3. Every 2 seconds, dribble one more header line ("X-Pad: pad\r\n") to keep the
   connection under the server's 5-second timeout.
The server stays stuck inside handle_client() reading byte after byte.

  Mode "slow":  one slow connection (enough to hang the whole server).
  Mode "flood": many slow connections at once (not even needed here, but shows
                the classic form of the attack).

Why the DAYTIME server is NOT crashed
-------------------------------------
crash_daytime.py tries the usual trick: connect, then abort with a TCP RST
(SO_LINGER = 0) so the server's send() hits a broken connection. On Linux a
first write to a reset socket returns the error ECONNRESET (code 104) instead
of raising SIGPIPE, and the daytime server checks the send() return value:

    if (sent <= 0) { print "Send failed"; break; }

It breaks, closes the client, and goes on to the next one. The test ran 200
reset connections; the server logged "Send failed: 104" each time and kept
serving. So the provided daytime server resists this attack. The web server
(Slowloris) is the working answer.

Testing on Linux
----------------
The provided web_server.cpp only compiles on Windows (it includes <windows.h>).
web_server_linux.cpp is the same program with ONLY the three Windows-specific
lines swapped for their POSIX equivalents:
  - #include <windows.h>            -> #include <sys/stat.h>
  - GetFileAttributesA() in is_dir  -> stat()
  - select(0, ...)                  -> select(s + 1, ...)   (Linux needs maxfd+1)
  - '\' path separators             -> '/'
None of these touch the vulnerable loop (iterative accept + per-byte 5 s read),
which is byte-for-byte identical. The attack works the same against the real
Windows build, because Slowloris is pure TCP.

  g++ -std=c++17 -Wall -Wextra -o web_server_linux web_server_linux.cpp
  ./web_server_linux 8080 www                 # terminal 1
  python3 crash_webserver.py slow             # terminal 2
  curl -m 5 http://127.0.0.1:8080/            # terminal 3 -> no reply (hangs)

On Windows (the provided build), run web_server.exe 8080 www and then, from any
machine with Python:  python crash_webserver.py slow <server-ip> 8080

The fix (this is exactly what Task 9 and Task 10 do)
---------------------------------------------------
Serve each client on its own thread (Task 9, thread_server/web_server) or use
select() to handle many clients in one thread (Task 10, select_server). Then one
slow client can no longer block the others. A real server would also cap the
TOTAL time allowed for reading the whole request head, not just the time per
byte, so a slow client is dropped instead of served forever.
