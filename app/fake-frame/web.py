"""What the fake frame and the fake mailbox share: answering HTTP, and breaking it on purpose."""
import json
import socket
import struct
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit


class ApiError(Exception):
    def __init__(self, status, code, message, **more):
        super().__init__(message)
        self.status, self.body = status, {"error": {"code": code, "message": message, **more}}


class Handler(BaseHTTPRequestHandler):
    """Subclasses have `route(method, path, query)` and `trouble`, the switches of their page."""
    protocol_version = "HTTP/1.1"
    sys_version = ""
    timeout = 60
    most_body = 60_000_000

    def log_message(self, *args):
        pass

    def do_GET(self): self.run("GET")
    def do_POST(self): self.run("POST")
    def do_PUT(self): self.run("PUT")
    def do_DELETE(self): self.run("DELETE")

    def run(self, method):
        self.left = 0
        url = urlsplit(self.path)
        try:
            if self.trouble["offline"] and not url.path.startswith("/fake"):
                return self.hang_up()
            size = self.headers.get("Content-Length", "0")
            if not size.isdigit():
                raise ApiError(400, "bad_request", "bad Content-Length")
            self.left = int(size)
            self.route(method, url.path, parse_qs(url.query))
        except ApiError as e:
            self.send_json(e.status, e.body)
        except (BrokenPipeError, ConnectionResetError, socket.timeout):
            self.close_connection = True

    def only_here(self, method):
        """The pages under /fake are for this computer, and not for other web pages open on it."""
        if not self.client_address[0].startswith("127."):
            raise ApiError(404, "not_found", "only on the computer itself")
        if method == "POST" and self.headers.get("Origin", "").split("//")[-1] not in ("", self.headers.get("Host", "")):
            raise ApiError(403, "bad_request", "only from this page")

    def bearer(self):
        kind, _, token = self.headers.get("Authorization", "").partition(" ")
        return token if kind == "Bearer" else ""

    def read_some(self, n):
        part = self.rfile.read(min(n, self.left))
        self.left -= len(part)
        return part

    def receive_body(self, write, note):
        """Passes the body on in parts. False if it did not arrive whole, then nothing must be answered."""
        size, drop = self.left, self.trouble["dropNext"] > 0
        self.trouble["dropNext"] -= drop
        while self.left:
            part = self.read_some(16384)
            if not part:
                note("The connection was lost in the middle of a photo")
                self.close_connection = True
                return False
            write(part)
            if drop and self.left < size / 2:
                note("Dropped the connection on purpose")
                self.hang_up()
                return False
            if self.trouble["bytesPerSecond"]:
                time.sleep(len(part) / self.trouble["bytesPerSecond"])
        return True

    def read_json(self):
        if self.left > 65536:
            raise ApiError(413, "too_large", "too much JSON")
        try:
            return json.loads(self.read_some(self.left) or b"{}")
        except ValueError:
            raise ApiError(400, "bad_request", "that is not JSON")

    def skip_body(self):
        """Reads what is left, so the phone gets the answer and not a broken connection."""
        if self.left > self.most_body:
            self.close_connection = True
            return
        while self.left and self.read_some(65536):
            pass

    def hang_up(self):
        self.close_connection = True
        try:
            # Closing with zero wait sends a reset, like a frame that lost power.
            self.connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            self.connection.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass

    def send_json(self, status, body):
        self.send(status, "application/json; charset=utf-8", json.dumps(body, ensure_ascii=False).encode())

    def send_page(self, text):
        self.send(200, "text/html; charset=utf-8", text.encode())

    def send(self, status, kind, body):
        self.skip_body()    # on a connection that stays open, the rest would count as the next call
        self.send_response(status)
        if kind:
            self.send_header("Content-Type", kind)
        if status != 204:
            self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


class Server(ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, request, client_address):
        if not isinstance(sys.exc_info()[1], (ConnectionError, socket.timeout)):
            super().handle_error(request, client_address)
