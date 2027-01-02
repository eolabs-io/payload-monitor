"""The board's HTTPS code against HTTPS servers on this computer, good and bad.

test.sh builds the program it needs and sets POST_OVER_HTTPS."""
import http.server
import json
import os
import ssl
import subprocess
import tempfile
import threading
import time
import unittest

PROGRAM = os.environ["POST_OVER_HTTPS"]
KEY = "device-key-for-tests-only"
DAY = 24 * 3600
UPLOAD = json.dumps({
    "device": "SF1", "boot": "8f3a21c4", "done": [], "rejected": [],
    "status": {"state": "ok", "problems": [], "network": "wired", "send_interval_s": 10},
    "samples": [{"id": "SF1-8f3a21c4-%d" % n, "utc_ms": n, "TT-101_degC": 1.5, "padding": n} for n in range(100)]})
SAVED = b'HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{"saved": 100, "commands": []}'


def openssl(folder, *arguments):
    subprocess.run(["openssl", *arguments], cwd=folder, check=True, capture_output=True)


def make_root(folder, name):
    openssl(folder, "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", name + ".key", "-out", name + ".pem",
            "-days", "30", "-subj", "/CN=" + name, "-addext", "keyUsage=critical,keyCertSign")


def make_certificate(folder, name, host, key=("ec", "-pkeyopt", "ec_paramgen_curve:prime256v1")):
    openssl(folder, "req", "-newkey", *key, "-nodes", "-keyout", name + ".key", "-out", name + ".csr", "-subj", "/CN=x")
    with open(os.path.join(folder, name + ".ext"), "w") as extensions:
        extensions.write("subjectAltName=DNS:" + host)
    openssl(folder, "x509", "-req", "-in", name + ".csr", "-CA", "root.pem", "-CAkey", "root.key", "-CAcreateserial",
            "-days", "10", "-extfile", name + ".ext", "-out", name + ".pem")


class Canned(http.server.BaseHTTPRequestHandler):
    """Notes what it is sent, and gives the reply in its server."""

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"])).decode()
        self.server.received.append((self.requestline, self.headers["Authorization"], body))
        self.wfile.write(self.server.reply)

    def do_GET(self):
        self.server.received.append((self.requestline, self.headers["Authorization"]))
        self.wfile.write(self.server.reply)

    def log_message(self, *arguments):
        pass


class Keeping(Canned):
    """Keeps its connections, for as many requests as its server allows on each."""
    protocol_version = "HTTP/1.1"

    def setup(self):
        super().setup()
        self.server.connections.append(self)
        self.requests = 0

    def do_POST(self):
        super().do_POST()
        self.requests += 1
        self.close_connection = self.requests == self.server.requests_max


class HttpsServerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.folder = folder.name
        make_root(cls.folder, "root")
        make_root(cls.folder, "stranger")
        make_certificate(cls.folder, "good", "localhost")
        make_certificate(cls.folder, "rsa", "localhost", key=("rsa:2048",))
        make_certificate(cls.folder, "other", "example.com")

    def serve(self, reply=SAVED, certificate="good", handler=Canned, requests_max=None):
        """Starts a server and returns its address. self.received is what it was sent."""
        server = http.server.HTTPServer(("127.0.0.1", 0), handler)
        server.reply = reply
        server.requests_max = requests_max
        server.connections = self.connections = []
        server.received = self.received = []
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(self.path(certificate + ".pem"), self.path(certificate + ".key"))
        server.socket = context.wrap_socket(server.socket, server_side=True)
        return self.start(server)

    def start(self, server):
        server.handle_error = lambda *arguments: None  # refused connections are expected
        thread = threading.Thread(target=server.serve_forever, args=(0.01,))
        thread.start()
        self.addCleanup(server.server_close)
        self.addCleanup(thread.join)
        self.addCleanup(server.shutdown)
        return "https://localhost:%d" % server.server_port

    def path(self, name):
        return os.path.join(self.folder, name)

    def post(self, url, *version, key=KEY, roots="root.pem", utc_s=None, **environment):
        """Sends UPLOAD, or downloads that version, twice. Returns the outcome, which must be the same both times."""
        utc_s = int(time.time()) if utc_s is None else utc_s
        done = subprocess.run([PROGRAM, url, key, self.path(roots), str(utc_s), *version], input=UPLOAD, text=True, timeout=60,
                              capture_output=True, env=dict(os.environ, **environment))
        self.assertEqual((0, ""), (done.returncode, done.stderr))
        outcomes = done.stdout.splitlines()
        self.assertEqual(1, len(set(outcomes)), outcomes)
        return outcomes[0]

    def test_the_server_gets_the_readings_and_the_key(self):
        self.assertEqual('200 {"saved": 100, "commands": []}', self.post(self.serve()))
        self.assertEqual([("POST /v1/samples HTTP/1.0", "Bearer " + KEY, UPLOAD)] * 2, self.received)
        self.assertGreater(len(UPLOAD), 4096)  # more than one piece of encrypted data

    def keep(self, body=b'{"saved": 100}', **options):
        head = b"HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n"
        return self.serve(head % len(body) + body, handler=Keeping, **options)

    def test_uses_a_connection_again_if_the_server_keeps_it(self):
        self.assertEqual('200 {"saved": 100}', self.post(self.keep()))
        self.assertEqual((2, 1), (len(self.received), len(self.connections)))

    def test_connects_again_if_the_server_hung_up_in_the_meantime(self):
        self.assertEqual('200 {"saved": 100}', self.post(self.keep(requests_max=1)))
        self.assertEqual((2, 2), (len(self.received), len(self.connections)))

    def test_a_reply_shorter_than_the_server_says_is_no_answer(self):
        self.assertEqual("no answer", self.post(self.serve(b"HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\n{}")))

    def test_the_largest_reply_that_fits_keeps_the_connection(self):
        head = b"HTTP/1.1 200 OK\r\nContent-Length: 8000\r\n\r\n"
        body = b"x" * 8000
        self.assertEqual("200 " + body.decode(), self.post(self.serve(head + body, handler=Keeping)))
        self.assertEqual(1, len(self.connections))

    def test_an_rsa_certificate_works_too(self):
        self.assertTrue(self.post(self.serve(certificate="rsa")).startswith("200 "))

    def test_a_refusal_by_the_server_is_passed_on(self):
        self.assertEqual("401 no", self.post(self.serve(b"HTTP/1.1 401 Unauthorized\r\n\r\nno")))

    def refused_certificate(self, url, **options):
        self.assertEqual("the server's certificate is not trusted", self.post(url, **options))

    def test_refuses_a_certificate_from_a_stranger(self):
        self.refused_certificate(self.serve(), roots="stranger.pem")

    def test_refuses_a_certificate_for_another_name(self):
        self.refused_certificate(self.serve(certificate="other"))

    def test_refuses_a_certificate_outside_its_dates(self):
        url = self.serve()
        self.refused_certificate(url, utc_s=int(time.time()) + 11 * DAY)
        self.refused_certificate(url, utc_s=int(time.time()) - 2 * DAY)

    def test_refuses_every_certificate_until_the_time_is_known(self):
        self.refused_certificate(self.serve(), utc_s=0)

    def test_nothing_is_sent_when_the_certificate_is_refused(self):
        self.refused_certificate(self.serve(certificate="other"))
        self.assertEqual([], self.received)

    def test_says_when_the_server_cannot_be_reached(self):
        self.assertEqual("cannot reach the server", self.post("https://localhost:1"))
        self.assertEqual("cannot reach the server", self.post("https://no-such-name.invalid"))

    def test_says_when_the_server_does_not_use_encryption(self):
        plain = http.server.HTTPServer(("127.0.0.1", 0), Canned)
        self.assertEqual("could not agree on encryption", self.post(self.start(plain)))

    def test_a_reply_must_be_whole_and_fit(self):
        self.assertEqual("no answer", self.post(self.serve(b"")))
        self.assertEqual("no answer", self.post(self.serve(b"HTTP/1.1 200 OK\r\n")))
        largest = b"HTTP/1.1 200 OK\r\n\r\n".ljust(8191, b"x")
        self.assertTrue(self.post(self.serve(largest)).endswith("x"))
        self.assertEqual("the reply was too long", self.post(self.serve(largest + b"x")))

    def test_gives_up_on_a_conversation_that_takes_too_long(self):
        self.assertEqual("the server took too long", self.post(self.serve(), SLOW_NETWORK="1"))

    def test_downloads_firmware(self):
        head = b"HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n\r\n"
        for size in (0, 1, 8192 - len(head), 8193, 300000):
            file = (bytes(range(251)) * 1200)[:size]
            self.assertEqual("ok %d %d" % (size, self.sum(file)), self.post(self.serve(head + file), "1.3.0"))
            self.assertEqual([("GET /v1/firmware/1.3.0 HTTP/1.0", "Bearer " + KEY)] * 2, self.received)

    def sum(self, file):
        total = 0
        for byte in file:
            total = (total * 31 + byte) % 2**32
        return total

    def test_downloads_only_from_a_server_that_has_the_firmware(self):
        missing = self.serve(b"HTTP/1.1 404 Not Found\r\n\r\nnothing here")
        self.assertEqual("the server does not have this firmware 0 0", self.post(missing, "1.3.0"))
        self.assertEqual("no answer 0 0", self.post(self.serve(b""), "1.3.0"))
        self.assertEqual("no answer 0 0", self.post(self.serve(b"HTTP/1.1 200 OK\r\n"), "1.3.0"))
        self.assertEqual("no answer 0 0", self.post(self.serve(b"x" * 20000), "1.3.0"))
        self.assertEqual("the server's certificate is not trusted 0 0",
                         self.post(self.serve(certificate="other"), "1.3.0"))
        self.assertEqual("cannot reach the server 0 0", self.post("https://localhost:1", "1.3.0"))

    def test_a_download_stops_when_it_is_told_to(self):
        url = self.serve(b"HTTP/1.1 200 OK\r\n\r\n" + b"x" * 300000)
        size = int(self.post(url, "1.3.0", FULL_AT="20000").split()[-2])
        self.assertTrue(20000 < size <= 20000 + 8192, size)

    def test_gives_up_on_a_download_that_takes_too_long(self):
        url = self.serve(b"HTTP/1.1 200 OK\r\n\r\n" + b"x" * 3000000)
        self.assertRegex(self.post(url, "1.3.0", SLOW_NETWORK="1"), "^the server took too long ")

    def test_will_not_start_without_what_it_needs(self):
        self.assertEqual("cannot start: no server set, see README", self.post(""))
        self.assertEqual("cannot start: SERVER_URL must look like https://name", self.post("http://localhost"))
        self.assertEqual("cannot start: encryption did not start", self.post("https://localhost", roots="none.pem"))
        self.assertEqual("cannot start: encryption did not start", self.post("https://localhost", BROKEN_RANDOM="1"))


if __name__ == "__main__":
    unittest.main()
