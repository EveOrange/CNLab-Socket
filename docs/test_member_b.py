"""Member B independent socket tests. Run in WSL: python3 docs/test_member_b.py."""
import hashlib
import pathlib
import socket
import subprocess
import tempfile
import threading

CLIENT = pathlib.Path(__file__).resolve().parents[1] / "client"
passed = 0


def exact(conn, n):
    result = bytearray()
    while len(result) < n:
        part = conn.recv(min(113, n - len(result)))
        assert part, "unexpected EOF"
        result.extend(part)
    return bytes(result)


def line(conn):
    data = bytearray()
    while True:
        c = exact(conn, 1)
        if c == b"\n":
            return data.decode()
        data.extend(c)


def send(conn, data):
    # Deliberately fragment status lines and binary payloads.
    for start in range(0, len(data), 997 if len(data) > 4096 else 1):
        conn.sendall(data[start:start + (997 if len(data) > 4096 else 1)])


def run(name, commands, steps, setup=lambda p: None, check=lambda p: None, code=0):
    global passed
    with tempfile.TemporaryDirectory(prefix="member_b_") as tmp:
        base = pathlib.Path(tmp)
        local = base / "client_files"
        local.mkdir()
        setup(local)
        failures = []
        listener = socket.socket()
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind(("127.0.0.1", 9000))
        listener.listen()
        listener.settimeout(10)

        def serve():
            try:
                with listener.accept()[0] as conn:
                    conn.settimeout(10)
                    for expected, answer, payload in steps:
                        actual = line(conn)
                        assert actual == expected, (actual, expected)
                        if callable(answer):
                            answer(conn, local)
                        else:
                            send(conn, answer)
                        if payload is not None:
                            assert exact(conn, len(payload)) == payload
                            send(conn, b"OK\n")
                    assert conn.recv(1) == b"", "client did not close"
            except Exception as exc:
                failures.append(exc)
            finally:
                listener.close()

        worker = threading.Thread(target=serve)
        worker.start()
        proc = subprocess.run([str(CLIENT)], input=commands, text=True,
                              capture_output=True, cwd=base, timeout=15)
        worker.join(12)
        assert not worker.is_alive(), name
        assert not failures, (name, failures, proc.stdout, proc.stderr)
        assert proc.returncode == code, (name, proc.stdout, proc.stderr)
        check(local)
        passed += 1
        print("PASS", name)
        return proc


OK = b"OK\n"
PING = ("PING", b"OK PONG\n", None)
QUIT = ("QUIT", OK, None)
ordinary = [PING, ("LS", b"OK 11\nD demo\nF a\n", None),
            ("PWD", b"OK /\n", None)]
for request in ["MKDIR demo", "CD demo", "TOUCH a", "RM a", "CD ..", "RMDIR demo"]:
    ordinary.append((request, OK, None))
ordinary += [("LS", b"OK 0\n", None), QUIT]
run("all ordinary commands, help, invalid input, empty LS, graceful quit",
    "help\nbogus\ncd\nping\nls\npwd\nmkdir demo\ncd demo\ntouch a\nrm a\ncd ..\nrmdir demo\nls\nquit\n",
    ordinary)
run("stdin EOF sends QUIT", "", [QUIT])

data = {"text": ("你好 socket\n" * 12000).encode(),
        "binary": bytes(range(256)) * 1100, "empty": b""}
def seed(p):
    for name, content in data.items():
        (p / name).write_bytes(content)
steps = [(f"PUT {name} {len(content)}", b"READY\n", content)
         for name, content in data.items()] + [QUIT]
run("multi-file upload: text, binary, empty; fragmented server reads",
    "put text binary empty\nquit\n", steps, setup=seed)
def verify(p):
    for name, content in data.items():
        assert hashlib.sha256((p / name).read_bytes()).digest() == hashlib.sha256(content).digest()
run("multi-file download, SHA256 equality, fragmented responses",
    "get text binary empty\nquit\n",
    [(f"GET {name}", f"OK {len(content)}\n".encode() + content, None)
     for name, content in data.items()] + [QUIT], check=verify)

def local_bad(p):
    (p / "existing").write_bytes(b"keep")
    (p / "link").symlink_to("/tmp", target_is_directory=True)
    (p / "filelink").symlink_to("/etc/hosts")
def unchanged(p):
    assert (p / "existing").read_bytes() == b"keep"
    assert not (p / "missing").exists()
run("local missing, traversal, absolute, symlinks, missing parent, no overwrite",
    "get existing ../escape /tmp/escape link/escape filelink absent/a\n"
    "put missing ../escape /etc/hosts filelink\nping\nquit\n",
    [PING, QUIT], setup=local_bad, check=unchanged)
def not_missing(p):
    assert not (p / "missing").exists()

run("ERR recovery, rejected upload sends no payload, download removes placeholder",
    "put text\nget missing\nmkdir exists\nrmdir busy\ncd ../..\nping\nquit\n",
    [("PUT text " + str(len(data["text"])), b"ERR exists\n", None),
     ("GET missing", b"ERR missing\n", None),
     ("MKDIR exists", b"ERR exists\n", None),
     ("RMDIR busy", b"ERR not empty\n", None),
     ("CD ../..", b"ERR outside root\n", None), PING, QUIT],
    setup=seed, check=lambda p: not_missing(p))

for invalid in [b"OK -1\n", b"OK +1\n", b"OK 18446744073709551616\n",
                b"OK 1x\n", b"OK \n", b"READY\n", b"ERR\n"]:
    run("invalid GET response " + repr(invalid), "get missing\nping\n",
        [("GET missing", invalid, None)], code=1, check=not_missing)
for invalid in [b"OK -1\n", b"OK 18446744073709551616\n"]:
    run("invalid LS length " + repr(invalid), "ls\nping\n",
        [("LS", invalid, None)], code=1)

def cut(data):
    def answer(conn, p):
        send(conn, data)
        conn.shutdown(socket.SHUT_WR)
    return answer
run("interrupted download cleans partial file", "get missing\nping\n",
    [("GET missing", cut(b"OK 100000\npartial"), None)], code=1, check=not_missing)
run("interrupted status line", "ping\n", [("PING", cut(b"OK PO"), None)], code=1)
run("interrupted LS", "ls\n", [("LS", cut(b"OK 10\nx"), None)], code=1)
run("unexpected READY on ordinary command", "pwd\n",
    [("PWD", b"READY\n", None)], code=1)
run("invalid PUT handshake", "put text\n",
    [("PUT text " + str(len(data["text"])), b"OK\n", None)], setup=seed, code=1)

def shrink(conn, p):
    (p / "text").write_bytes(b"")
    send(conn, b"READY\n")
run("upload source shrinks after advertised length: close session", "put text\nping\n",
    [("PUT text " + str(len(data["text"])), shrink, None)], setup=seed, code=1)

def upload_err(conn, p):
    send(conn, b"READY\n")
    assert exact(conn, len(data["text"])) == data["text"]
    send(conn, b"ERR disk full\n")
run("PUT final ERR permits next command", "put text\nping\nquit\n",
    [("PUT text " + str(len(data["text"])), upload_err, None), PING, QUIT], setup=seed)


def verify_nested(p):
    assert (p / "ok").read_bytes() == b"abc"
    assert not (p / "escape").exists()

def nested(p):
    (p / "sub").mkdir()
    (p / "link").symlink_to("/tmp", target_is_directory=True)
run("safe parent traversal and rejection of symlink before dotdot",
    "get link/../escape\nget sub/../ok\nquit\n",
    [("GET sub/../ok", b"OK 3\nabc", None), QUIT], setup=nested,
    check=lambda p: verify_nested(p))

def disconnect_upload(conn, p):
    send(conn, b"READY\n")
    conn.shutdown(socket.SHUT_RDWR)
run("peer disconnects during upload", "put binary\nping\n",
    [("PUT binary " + str(len(data["binary"])), disconnect_upload, None)],
    setup=seed, code=1)
print(f"{passed} independent Mock Server cases passed")
