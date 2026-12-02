#!/usr/bin/env python3
"""webserv functional + stress tests.  Usage: python3 tests/run_tests.py <server_pid> [--quick]
Run from the project root with: ./webserv configs/default.conf"""
import os, socket, struct, subprocess, sys, threading, time

PID = int(sys.argv[1])
QUICK = "--quick" in sys.argv
HOST, PORT = "127.0.0.1", 8080
fails = []


def raw(data, timeout=10, port=PORT, shut=False):
    """Send raw bytes, return the whole answer (server closes after each response)."""
    s = socket.create_connection((HOST, port), timeout=timeout)
    out = b""
    try:
        s.sendall(data)
        if shut:
            s.shutdown(socket.SHUT_WR)
        while True:
            c = s.recv(65536)
            if not c:
                return out
            out += c
    except socket.timeout:
        return out + b"<<TIMEOUT>>"
    except (ConnectionResetError, BrokenPipeError, OSError):
        return out + b"<<RESET>>"   # server answered/closed before we finished sending
    finally:
        s.close()


def req(method, path, body=b"", headers=None, port=PORT, timeout=10):
    h = {"Host": "localhost"}
    h.update(headers or {})
    if body and "Transfer-Encoding" not in h:
        h["Content-Length"] = str(len(body))
    head = "%s %s HTTP/1.1\r\n" % (method, path) + "".join("%s: %s\r\n" % kv for kv in h.items()) + "\r\n"
    return raw(head.encode() + body, timeout=timeout, port=port)


def status(resp):
    try:
        return int(resp.split(b" ", 2)[1])
    except Exception:
        return None


def header(resp, name):
    for line in resp.split(b"\r\n\r\n", 1)[0].split(b"\r\n")[1:]:
        k, _, v = line.partition(b":")
        if k.strip().lower() == name.lower().encode():
            return v.strip().decode()
    return None


def body(resp):
    return resp.split(b"\r\n\r\n", 1)[1] if b"\r\n\r\n" in resp else b""


def check(name, cond, info=""):
    print(("  ok   " if cond else "  FAIL ") + name + ("" if cond else "   -> " + str(info)[:300]))
    if not cond:
        fails.append(name)


def expect(name, resp, code):
    check("%s [%d]" % (name, code), status(resp) == code, resp[:200])


def alive(group):
    try:
        os.kill(PID, 0)
        ok = open("/proc/%d/stat" % PID).read().split()[2] != "Z"
    except OSError:
        ok = False
    check("server alive after: " + group, ok)
    if not ok:
        print("SERVER IS DEAD, stopping"); summary(); sys.exit(1)


def nfds():
    return len(os.listdir("/proc/%d/fd" % PID))


def rss_kb():
    for l in open("/proc/%d/status" % PID):
        if l.startswith("VmRSS"):
            return int(l.split()[1])


def children():
    out = subprocess.run(["ps", "-o", "pid=,stat=,cmd=", "--ppid", str(PID)], capture_output=True, text=True).stdout
    return [l for l in out.splitlines() if l.strip()]


def zombies():
    out = subprocess.run(["ps", "-eo", "pid=,ppid=,stat=,comm="], capture_output=True, text=True).stdout
    return [l for l in out.splitlines() if len(l.split()) >= 3 and l.split()[2].startswith("Z")]


def wait_for(cond, secs):
    end = time.time() + secs
    while time.time() < end:
        if cond():
            return True
        time.sleep(0.2)
    return cond()


def summary():
    print("\n==== %d failure(s) ====" % len(fails))
    for f in fails:
        print("  - " + f)


base_fd, base_rss = nfds(), rss_kb()
print("baseline: fds=%d rss=%dkB" % (base_fd, base_rss))

print("\n[basic]")
r = req("GET", "/"); expect("GET /", r, 200)
r = req("GET", "/nothing"); expect("GET /nothing", r, 404)
check("custom 404 page", b"Custom 404" in body(r), body(r)[:100])
expect("GET /errors/404.html", req("GET", "/errors/404.html"), 200)
expect("GET /../etc/passwd", raw(b"GET /../etc/passwd HTTP/1.1\r\nHost: x\r\n\r\n"), 403)
expect("GET /static/../../etc/passwd", raw(b"GET /static/../../etc/passwd HTTP/1.1\r\nHost: x\r\n\r\n"), 403)
r = req("PUT", "/"); expect("PUT /", r, 405); check("405 has Allow", header(r, "Allow") == "GET", header(r, "Allow"))
r = req("FOO", "/"); expect("FOO /", r, 405); check("FOO has Allow", header(r, "Allow") is not None)
expect("DELETE on GET-only /", req("DELETE", "/index.html"), 405)
r = req("GET", "/redirect"); expect("redirect", r, 301)
check("Location is '/'", header(r, "Location") == "/", header(r, "Location"))
r = req("GET", "/uploads/"); expect("autoindex /uploads/", r, 200)
check("autoindex has links under /uploads/", b'href="/uploads/' in r, body(r)[:200])
r = req("GET", "/static"); expect("GET /static (no slash)", r, 301)
check("-> Location /static/", header(r, "Location") == "/static/", header(r, "Location"))
r = req("GET", "/static/"); expect("GET /static/ serves index", r, 200)
check("index content", b"static index" in body(r))
expect("dir without index/autoindex", req("GET", "/static/noindex/"), 403)
expect("header case-insensitive (content-LENGTH)", raw(b"POST /uploads/ci.txt HTTP/1.1\r\nhOsT: x\r\ncontent-LENGTH: 3\r\n\r\nabc"), 201)
check("ci body stored", open("www/uploads/ci.txt", "rb").read() == b"abc")
req("DELETE", "/uploads/ci.txt")
alive("basic")

print("\n[upload / delete]")
expect("POST /uploads/a.txt", req("POST", "/uploads/a.txt", b"hello"), 201)
r = req("GET", "/uploads/a.txt"); expect("GET it back", r, 200); check("content == hello", body(r) == b"hello", body(r))
expect("DELETE it", req("DELETE", "/uploads/a.txt"), 204)
expect("DELETE again", req("DELETE", "/uploads/a.txt"), 404)
chunked = b"POST /uploads/ch.txt HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n7\r\n world!\r\nA\r\n0123456789\r\n0\r\n\r\n"
expect("chunked POST", raw(chunked), 201)
check("chunked stored un-chunked", open("www/uploads/ch.txt", "rb").read() == b"hello world!0123456789")
# chunked split over several TCP writes
s = socket.create_connection((HOST, PORT), timeout=5)
for part in [chunked[:50], chunked[50:70], chunked[70:]]:
    s.sendall(part); time.sleep(0.15)
r = s.recv(4096); s.close(); expect("chunked in pieces", r, 201)
req("DELETE", "/uploads/ch.txt")
alive("upload")

print("\n[body limits]")
expect("/login 2K > 1K limit", req("POST", "/login", b"x" * 2048), 413)
expect("/post_body 101 > 100", req("POST", "/post_body", b"x" * 101), 413)
r = req("POST", "/post_body", b"x" * 100); check("/post_body 100 not 413", status(r) != 413, r[:80])
# declared huge Content-Length but no body: must answer 413 right away, not wait
t = time.time(); r = raw(b"POST /login HTTP/1.1\r\nHost: x\r\nContent-Length: 999999999\r\n\r\n", timeout=5)
expect("huge Content-Length answered at once", r, 413); check("... quickly", time.time() - t < 2)
# chunked over the limit: stop reading and answer 413
s = socket.create_connection((HOST, PORT), timeout=5)
s.sendall(b"POST /login HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n")
r = b""
try:   # send one chunk over the 1K limit, then stop writing and read
    s.sendall(b"800\r\n" + b"y" * 2048 + b"\r\n"); r = s.recv(4096)
except (BrokenPipeError, ConnectionResetError):
    pass
s.close(); expect("chunked body over limit", r, 413)
alive("body limits")

print("\n[garbage]")
expect("blabla", raw(b"blabla\r\n\r\n"), 400)
r = raw(os.urandom(100 * 1024), shut=True, timeout=5); check("100KB random -> 400 or closed", (status(r) == 400 or r in (b"", b"<<RESET>>")) and b"TIMEOUT" not in r, r[:80])
expect("4-word request line", raw(b"GET / HTTP/1.1 extra\r\nHost: x\r\n\r\n"), 400)
expect("header without colon", raw(b"GET / HTTP/1.1\r\nHost x\r\n\r\n"), 400)
expect("huge header (64KB)", raw(b"GET / HTTP/1.1\r\nX-Big: " + b"a" * 65536 + b"\r\n\r\n"), 400)
expect("bad Content-Length", raw(b"POST /uploads/z HTTP/1.1\r\nHost: x\r\nContent-Length: abc\r\n\r\n"), 400)
expect("bad chunk size", raw(b"POST /uploads/z HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\nzz\r\nab\r\n0\r\n\r\n"), 400)
expect("ffff... chunk size (overflow)", raw(b"POST /uploads/z HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\nffffffffffffffff\r\nab\r\n0\r\n\r\n"), 400)
expect("uri without /", raw(b"GET index.html HTTP/1.1\r\nHost: x\r\n\r\n"), 400)
alive("garbage")

print("\n[CGI]")
r = req("GET", "/cgi-bin/test.py?a=1&b=two", headers={"X-Custom-Thing": "yo"}); expect("GET with query", r, 200)
b_ = body(r)
for needle in [b"Method: GET", b"Query String: a=1&amp;b=two", b"Gateway Interface: CGI/1.1", b"Server Protocol: HTTP/1.1",
               b"Script Filename: /", b"Path Info: /cgi-bin/test.py", b"HTTP_X_CUSTOM_THING: yo", b"Remote Addr: 127.0.0.1"]:
    check("env " + needle.decode(), needle in b_, b_[:600])
r = req("POST", "/cgi-bin/test.py", b"name=webserv", {"Content-Type": "application/x-www-form-urlencoded"}); expect("POST body", r, 200)
check("POST body echoed", b"name=webserv" in body(r)); check("CONTENT_LENGTH=12", b"Content-Length: 12" in body(r))
check("CONTENT_TYPE passed", b"Content-Type: application/x-www-form-urlencoded" in body(r))
r = raw(b"POST /cgi-bin/test.py HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nabcd\r\n3\r\nefg\r\n0\r\n\r\n")
expect("chunked POST to CGI", r, 200); check("CGI got un-chunked body", b"abcdefg" in body(r) and b"Content-Length: 7" in body(r), body(r)[-300:])
r = req("GET", "/cgi-bin/cwd.py"); expect("cwd.py", r, 200); check("CGI runs in its directory", b"relative-open-ok True" in r, r[-200:])
expect("bad headers -> 500", req("GET", "/cgi-bin/badheaders.py"), 500)
expect("crash -> 500", req("GET", "/cgi-bin/crash.py"), 500)
expect("missing script -> 404", req("GET", "/cgi-bin/nope.py"), 404)
expect("POST missing script -> 404", req("POST", "/cgi-bin/nope.py", b"x"), 404)
expect("custom Status 418", req("GET", "/cgi-bin/error.py"), 418)
expect("shell CGI", req("GET", "/cgi-bin/test.sh?q=1"), 200)
alive("CGI basic")

print("\n[CGI concurrency / timeout / disconnect]")
fd0 = nfds()
# infinite loop in the background while other requests are served
res = {}
def slow(): res["loop"] = req("GET", "/cgi-bin/loop.py", timeout=45)
th = threading.Thread(target=slow); th.start(); time.sleep(1)
t = time.time(); r = req("GET", "/"); check("GET / served during running CGI", status(r) == 200 and time.time() - t < 1, time.time() - t)
r = req("GET", "/cgi-bin/test.py"); check("other CGI served meanwhile", status(r) == 200)
check("loop child exists", any("loop.py" in c for c in children()), children())
if not QUICK:
    th.join(); expect("infinite loop -> 504", res["loop"], 504)
    check("loop child killed", wait_for(lambda: not any("loop.py" in c for c in children()), 3), children())
# client disconnects while CGI runs
nloops = lambda: sum("loop.py" in c for c in children())
before = nloops()
s = socket.create_connection((HOST, PORT)); s.sendall(b"GET /cgi-bin/loop.py HTTP/1.1\r\nHost: x\r\n\r\n")
check("loop started", wait_for(lambda: nloops() > before, 3))
s.close()
check("child killed after client disconnect", wait_for(lambda: nloops() == before, 3), children())
if QUICK:
    th.join()
check("fds back to baseline after CGI tests", wait_for(lambda: nfds() <= fd0, 3), (nfds(), fd0))
check("no zombies", not zombies(), zombies())
alive("CGI timeout/disconnect")

print("\n[idle timeout]")
s = socket.create_connection((HOST, PORT)); s.settimeout(40); t = time.time()
s2 = socket.create_connection((HOST, PORT)); s2.settimeout(40); s2.sendall(b"GET / HTTP/1.1\r\nHost: x\r\n")  # no final blank line
try:
    got = s.recv(10); d = time.time() - t
    check("silent client closed after ~30s", got == b"" and 28 <= d <= 34, (got, d))
    got2 = s2.recv(10); check("missing blank line closed too", got2 == b"", got2)
except socket.timeout:
    check("silent client closed after ~30s", False, "still open after 40s")
s.close(); s2.close()
alive("idle timeout")

print("\n[multiple servers / ports]")
mp = subprocess.Popen(["./webserv", "tests/multi.conf"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(0.5)
r1 = req("GET", "/", port=8081); r2 = req("GET", "/", port=8082)
check("8081 serves www/index.html", status(r1) == 200 and body(r1) == open("www/index.html", "rb").read())
check("8082 serves www/static/index.html", status(r2) == 200 and b"static index" in body(r2))
mp.terminate(); mp.wait()
p = subprocess.run(["./webserv", "tests/dup.conf"], capture_output=True, text=True, timeout=5)
check("duplicate listen fails cleanly", p.returncode == 1 and "Error" in p.stderr, (p.returncode, p.stderr))
p = subprocess.run(["./webserv", "configs/default.conf"], capture_output=True, text=True, timeout=5)
check("second webserv on used port fails cleanly", p.returncode == 1 and "bind" in p.stderr, (p.returncode, p.stderr))
alive("multi servers")

print("\n[stress]")
def many(n, fn):
    out = [None] * n
    ths = [threading.Thread(target=lambda i=i: out.__setitem__(i, fn())) for i in range(n)]
    for t in ths: t.start()
    for t in ths: t.join()
    return out
r = many(300, lambda: status(req("GET", "/", timeout=20)))
check("300 concurrent GET / all 200", r.count(200) == 300, {x: r.count(x) for x in set(r)})
t = time.time(); r = many(60, lambda: status(req("GET", "/cgi-bin/concurrent.py", timeout=30)))
check("60 concurrent CGI all 200", r.count(200) == 60, {x: r.count(x) for x in set(r)}); print("     (60 CGI in %.1fs)" % (time.time() - t))
def early():
    s = socket.create_connection((HOST, PORT)); s.sendall(b"GET / HTT"); s.close()
many(100, early)
open("www/static/big.bin", "wb").write(os.urandom(20 * 1024 * 1024))
def rst():
    s = socket.create_connection((HOST, PORT)); s.sendall(b"GET /static/big.bin HTTP/1.1\r\nHost: x\r\n\r\n")
    s.recv(1000); s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0)); s.close()
many(20, rst)
r = req("GET", "/static/big.bin", timeout=30); check("20MB file complete", len(body(r)) == 20 * 1024 * 1024, len(body(r)))
os.remove("www/static/big.bin")
alive("stress")
check("fds back to baseline", wait_for(lambda: nfds() <= base_fd, 5), (nfds(), base_fd))
check("no zombies", not zombies(), zombies())
check("no leftover children", not children(), children())
print("     rss: %d kB -> %d kB" % (base_rss, rss_kb()))
summary()
sys.exit(1 if fails else 0)
