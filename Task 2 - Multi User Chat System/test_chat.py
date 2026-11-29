#!/usr/bin/env python3
"""Automatic test for the chat server. Start the server first: chat_server 6001
Run: python test_chat.py [host] [port]
"""
import socket
import sys
import time

HOST = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 6001

results = []

def check(name, ok):
    results.append(ok)
    print(("PASS " if ok else "FAIL ") + name)

def conn():
    s = socket.create_connection((HOST, PORT))
    s.settimeout(1.0)
    return s

def read(s, wait=0.8):
    time.sleep(wait)
    data = b""
    try:
        while True:
            chunk = s.recv(4096)
            if not chunk:
                break
            data += chunk
    except (socket.timeout, BlockingIOError, ConnectionResetError):
        pass
    return data.decode(errors="replace")

a = conn()
wa = read(a)
check("R3 default name userN + welcome", "You are user" in wa)

b = conn()
wb = read(b)
ja = read(a)
check("R8 join message reaches others", "joined" in ja)

a.sendall(b"/nick Anna\n")
b.sendall(b"/nick Omar\n")
read(a)
read(b)

a.sendall(b"Hello Omar\n")
check("R4 chat text goes to others with sender name",
      "Anna: Hello Omar" in read(b))

b.sendall(b"/who\n")
who_response = read(b)
check("R6 /who lists users", "Users: Anna Omar" in who_response)

b.sendall(b"/nick Anna\n")
check("R5 duplicate name rejected", "Error: that name is in use" in read(b))

b.sendall(b"/nick bad name!\n")
check("R5 invalid name rejected", "Error: name must be" in read(b))

b.sendall(b"/nick " + b"x" * 17 + b"\n")
check("R5 name longer than 16 rejected", "Error: name must be" in read(b))

# R9 partial line
c = conn()
read(c)
read(a)
read(b)
c.sendall(b"Hel")
time.sleep(1.0)
check("R9 partial line is not sent early", "Hel" not in read(a, 0.1))

c.sendall(b"lo\n")
check("R9 partial line completed as one line", ": Hello" in read(a))

# R9 merged lines
c.sendall(b"one\ntwo\r\nthree\n")
got = read(a)
check("R9 three merged lines handled as three",
      "one" in got and "two" in got and "three" in got and got.count(":") >= 3)

# long line
d = conn()
read(d)
d.sendall(b"y" * 3000)
response = read(d)
check("long line rejected", "Error: line too long" in response)
d.close()

b.sendall(b"/quit\n")
time.sleep(0.3)
closed = False
try:
    while True:
        if b.recv(4096) == b"":
            closed = True
            break
except ConnectionResetError:
    closed = True
except socket.timeout:
    closed = False

check("R7 /quit closes connection", closed)
check("R8 leave message", "Omar left" in read(a))

# R1: 60 clients
read(a)
read(c)
extra = []
for i in range(57):  # a and c are online, so 2 + 57 = 59, then one more = 60
    s = conn()
    extra.append(s)

s60 = conn()
extra.append(s60)
time.sleep(0.5)

s61 = conn()
w = read(s61)
check("R1 61st client is refused (server full)", "server full" in w)

for s in extra + [a, c, s61]:
    try:
        s.close()
    except OSError:
        pass

print()
print("%d/%d checks passed" % (sum(results), len(results)))
sys.exit(0 if all(results) else 1)
