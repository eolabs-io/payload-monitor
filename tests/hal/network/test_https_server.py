"""The board's HTTPS code against real servers, good and bad.

test.sh builds the program it needs and sets POST_OVER_HTTPS."""
import http.server
import json
import os
import ssl
import subprocess
import sys
import tempfile
import threading
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../../../server"))
import payload_monitor_server  # noqa: E402

PROGRAM = os.environ["POST_OVER_HTTPS"]
KEY = "device-key-for-tests-only"
DAY = 24 * 3600
UPLOAD = json.dumps({
    "device": "SF1", "boot": "8f3a21c4", "done": [], "rejected": [],
    "status": {"state": "ok", "problems": [], "network": "wired", "send_interval_s": 10},
    "samples": [{"id": "SF1-8f3a21c4-%d" % n, "utc_ms": n, "TT-101_degC": 1.5, "padding": n} for n in range(100)]})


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
    """Gives the reply in its server, whatever is asked."""

    def do_POST(self):
        self.rfile.read(int(self.headers["Content-Length"]))
        self.wfile.write(self.server.reply)

    def log_message(self, *arguments):
        pass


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

    def serve(self, server, certificate="good", version=ssl.TLSVersion.TLSv1_2):
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version = version
        context.load_cert_chain(self.path(certificate + ".pem"), self.path(certificate + ".key"))
        server.socket = context.wrap_socket(server.socket, server_side=True)
        server.handle_error = lambda *arguments: None  # refused connections are expected
        thread = threading.Thread(target=server.serve_forever, args=(0.01,))
        thread.start()
        self.addCleanup(server.server_close)
        self.addCleanup(thread.join)
        self.addCleanup(server.shutdown)
        return "https://localhost:%d" % server.server_port

    def serve_ours(self, **options):
        self.ours = payload_monitor_server.make_server(
            "127.0.0.1", 0, self.path(self.id() + ".db"), KEY, "admin-key-for-tests-only", quiet=True)
        return self.serve(self.ours, **options)

    def serve_canned(self, reply):
        server = http.server.HTTPServer(("127.0.0.1", 0), Canned)
        server.reply = reply
        return self.serve(server)

    def path(self, name):
        return os.path.join(self.folder, name)

    def post(self, url, key=KEY, roots="root.pem", utc_s=None, **environment):
        """Sends UPLOAD twice. Returns the outcome, which must be the same both times."""
        utc_s = int(time.time()) if utc_s is None else utc_s
        done = subprocess.run([PROGRAM, url, key, self.path(roots), str(utc_s)], input=UPLOAD, text=True, timeout=60,
                              capture_output=True, env=dict(os.environ, **environment))
        self.assertEqual((0, ""), (done.returncode, done.stderr))
        outcomes = done.stdout.splitlines()
        self.assertEqual(1, len(set(outcomes)), outcomes)
        return outcomes[0]

    def test_our_server_saves_the_readings(self):
        self.assertEqual('200 {"saved": 100, "commands": []}', self.post(self.serve_ours()))
        self.assertEqual(100, len(self.ours.store.latest_samples(1000)))
        self.assertGreater(len(UPLOAD), 4096)  # more than one piece of encrypted data

    def test_an_rsa_certificate_works_too(self):
        self.assertTrue(self.post(self.serve_ours(certificate="rsa")).startswith("200 "))

    def test_a_wrong_key_is_refused_by_the_server(self):
        self.assertTrue(self.post(self.serve_ours(), key="wrong").startswith("401 "))

    def refused_certificate(self, url, **options):
        self.assertEqual("the server's certificate is not trusted", self.post(url, **options))

    def test_refuses_a_certificate_from_a_stranger(self):
        self.refused_certificate(self.serve_ours(), roots="stranger.pem")

    def test_refuses_a_certificate_for_another_name(self):
        self.refused_certificate(self.serve_ours(certificate="other"))

    def test_refuses_a_certificate_outside_its_dates(self):
        url = self.serve_ours()
        self.refused_certificate(url, utc_s=int(time.time()) + 11 * DAY)
        self.refused_certificate(url, utc_s=int(time.time()) - 2 * DAY)

    def test_refuses_every_certificate_until_the_time_is_known(self):
        self.refused_certificate(self.serve_ours(), utc_s=0)

    def test_nothing_is_saved_when_the_certificate_is_refused(self):
        self.refused_certificate(self.serve_ours(certificate="other"))
        self.assertEqual([], self.ours.store.latest_samples(10))

    def test_says_when_the_server_cannot_be_reached(self):
        self.assertEqual("cannot reach the server", self.post("https://localhost:1"))
        self.assertEqual("cannot reach the server", self.post("https://no-such-name.invalid"))

    def test_says_when_the_server_does_not_use_encryption(self):
        plain = http.server.HTTPServer(("127.0.0.1", 0), Canned)
        plain.handle_error = lambda *arguments: None
        thread = threading.Thread(target=plain.serve_forever, args=(0.01,))
        thread.start()
        self.addCleanup(plain.server_close)
        self.addCleanup(thread.join)
        self.addCleanup(plain.shutdown)
        self.assertEqual("could not agree on encryption", self.post("https://localhost:%d" % plain.server_port))

    def test_a_reply_must_be_whole_and_fit(self):
        self.assertEqual("no answer", self.post(self.serve_canned(b"")))
        self.assertEqual("no answer", self.post(self.serve_canned(b"HTTP/1.1 200 OK\r\n")))
        largest = b"HTTP/1.1 200 OK\r\n\r\n".ljust(8191, b"x")
        self.assertTrue(self.post(self.serve_canned(largest)).endswith("x"))
        self.assertEqual("the reply was too long", self.post(self.serve_canned(largest + b"x")))

    def test_will_not_start_without_what_it_needs(self):
        self.assertEqual("cannot start: no server set, see README", self.post(""))
        self.assertEqual("cannot start: SERVER_URL must look like https://name", self.post("http://localhost"))
        self.assertEqual("cannot start: encryption did not start", self.post("https://localhost", roots="none.pem"))
        self.assertEqual("cannot start: encryption did not start", self.post("https://localhost", BROKEN_RANDOM="1"))


if __name__ == "__main__":
    unittest.main()
