"""The pretend board, which runs the board's real message code.

test.sh builds the program it needs and sets SIMULATOR."""
import contextlib
import http.server
import io
import json
import math
import os
import struct
import sys
import threading
import time
import unittest
from unittest import mock

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "../../simulator")))
import simulate  # noqa: E402

START_MS = 1798070400000


class SimulatedBoardTest(unittest.TestCase):
    def setUp(self):
        self.board = simulate.SimulatedBoard(os.environ["SIMULATOR"], boot="8f3a21c4", utc_ms=START_MS)
        self.addCleanup(self.board.close)

    def exchange(self, *commands, lose_reply=False):
        """One request from the board, answered as docs/api.md says. Returns what it sent."""
        sent = json.loads(self.board.next_request())
        reply = {"saved": len(sent["samples"]), "commands": commands}
        self.board.receive("" if lose_reply else json.dumps(reply))
        return sent

    def seconds(self, sent):
        return [(sample["utc_ms"] - START_MS) // 1000 for sample in sent["samples"]]

    def test_sends_a_reading_for_each_second(self):
        sent = self.exchange()
        self.assertEqual(("SF1", "8f3a21c4"), (sent["device"], sent["boot"]))
        self.assertEqual(list(range(10)), self.seconds(sent))
        self.assertEqual(23.09, sent["samples"][-1]["TT-101_degC"])
        self.assertIsNone(sent["samples"][-1]["XT-107X_uT"])

    def test_sends_its_status(self):
        status = self.exchange()["status"]
        self.assertEqual(("degraded", ["XT-107"], "wired"), (status["state"], status["problems"], status["network"]))
        self.assertEqual((9, 10, 0), (status["uptime_s"], status["waiting"], status["lost"]))

    def test_sends_the_health_of_the_chip(self):
        status = self.exchange()["status"]
        self.assertEqual((0, 41.459), (status["reset_causes"], status["chip_degC"]))
        self.assertEqual(51200, status["memory_free_min_bytes"])
        self.assertEqual(1536, status["stack_free_min_bytes"])

    def test_the_server_accepts_every_status_field(self):
        """It refuses the whole message if any other field is not a number or null."""
        for name, value in self.exchange()["status"].items():
            if name not in ("state", "problems", "network"):
                self.assertIsInstance(value, (int, float, type(None)), name)

    def test_a_lost_reply_causes_no_gaps_or_repeats(self):
        first = self.exchange(lose_reply=True)
        second = self.exchange()
        self.assertEqual(first["samples"], second["samples"][:10])
        self.assertEqual(list(range(20)), self.seconds(second))
        self.assertEqual(list(range(20, 30)), self.seconds(self.exchange()))

    def test_commands_are_carried_out_and_confirmed(self):
        self.exchange({"id": "cmd-1", "set_sample_interval_s": 10}, {"id": "cmd-2", "sample_now": True})
        sent = self.exchange()
        self.assertEqual(["cmd-1", "cmd-2"], sent["done"])
        self.assertEqual(2, len(sent["samples"]))  # the extra one, and one in 10 seconds
        self.assertEqual([], self.exchange()["done"])


def firmware(version, size=5000):
    """A file that the board takes for firmware."""
    head = struct.pack("<I16xBBHI", 0x96F3B83D, *version, 0)
    return head + bytes(size - len(head))


class UpdateTest(unittest.TestCase):
    def setUp(self):
        self.files = {}
        self.board = simulate.SimulatedBoard(os.environ["SIMULATOR"], boot="8f3a21c4", utc_ms=START_MS,
                                             download=lambda version: self.files.get(version))
        self.addCleanup(self.board.close)

    def exchange(self, *commands):
        sent = json.loads(self.board.next_request())
        self.board.receive(json.dumps({"saved": len(sent["samples"]), "commands": commands}))
        return sent

    def ask_for(self, version, size=5000):
        self.exchange({"id": "cmd-1", "update_firmware": {"version": version, "size": size}})
        self.assertEqual(["cmd-1"], self.exchange()["done"])
        return self.exchange()

    def test_new_firmware_starts_on_trial_and_is_kept_once_it_reaches_the_server(self):
        self.assertEqual({"version": "1.0.0", "on_trial": False, "problem": None}, self.exchange()["firmware"])
        self.files["1.1.0"] = firmware((1, 1, 0))
        before = self.ask_for("1.1.0")
        self.assertEqual(("1.0.0", "8f3a21c4"), (before["firmware"]["version"], before["boot"]))
        first = self.exchange()
        self.assertEqual({"version": "1.1.0", "on_trial": True, "problem": None}, first["firmware"])
        self.assertNotEqual("8f3a21c4", first["boot"])
        self.assertGreater(first["samples"][0]["utc_ms"], before["samples"][-1]["utc_ms"])
        self.assertFalse(self.exchange()["firmware"]["on_trial"])

    def test_an_update_that_fails_is_reported_and_changes_nothing(self):
        sent = self.ask_for("1.1.0")
        self.assertEqual({"version": "1.0.0", "on_trial": False,
                          "problem": "the server does not have this firmware"}, sent["firmware"])
        self.files["1.1.0"] = firmware((1, 1, 0), size=4999)
        self.exchange({"id": "cmd-2", "update_firmware": {"version": "1.1.0", "size": 5000}})
        self.exchange()
        self.assertEqual("the firmware was cut short", self.exchange()["firmware"]["problem"])
        self.assertEqual("8f3a21c4", self.exchange()["boot"])


class Recorder(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        self.server.received = self.path, self.headers["Authorization"], body
        self.send_response(self.server.status)
        self.end_headers()
        self.wfile.write(b"the reply")

    def do_GET(self):
        self.server.received = self.path, self.headers["Authorization"], b""
        self.send_response(self.server.status)
        self.end_headers()
        self.wfile.write(b"a file")

    def log_message(self, *arguments):
        pass


class SendingTest(unittest.TestCase):
    def with_server(self, status, send):
        """Returns the result of send(address) and what the server received."""
        with http.server.HTTPServer(("127.0.0.1", 0), Recorder) as server:
            server.status = status
            thread = threading.Thread(target=server.handle_request)
            thread.start()
            result = send("http://127.0.0.1:%d" % server.server_port)
            thread.join()
            return result, server.received

    def post(self, status):
        return self.with_server(status, lambda url: simulate.post(url, "a-key", "/v1/samples", "{}"))

    def run_until_the_first_pause(self, url):
        with mock.patch("sys.argv", ["simulate.py", os.environ["SIMULATOR"], url + "/"]), \
                mock.patch.dict(os.environ, PAYLOAD_MONITOR_DEVICE_KEY="a-key"), \
                mock.patch("time.sleep", side_effect=KeyboardInterrupt), \
                contextlib.redirect_stdout(io.StringIO()) as printed:
            self.assertRaises(KeyboardInterrupt, simulate.main)
        return printed.getvalue()

    def test_sends_readings_taken_now(self):
        printed, (path, key, body) = self.with_server(200, self.run_until_the_first_pause)
        self.assertEqual("sent 10 readings, reply: the reply\n", printed)
        self.assertEqual(("/v1/samples", "Bearer a-key"), (path, key))
        self.assertAlmostEqual(time.time(), json.loads(body)["samples"][0]["utc_ms"] / 1000, delta=30)

    def test_moves_while_someone_watches(self):
        sent, pauses = [], []
        replies = ['{"watched": true}', "", "never asked for"]

        def send(path, body):
            sent.append((path, json.loads(body)))
            return replies.pop(0)
        simulate.move("SF1", send, '{"watched": true}', clock=lambda: 10 + len(pauses) / 10, pause=pauses.append)
        self.assertEqual(["/v1/motion"] * 2, [path for path, _ in sent])
        self.assertEqual("SF1", sent[0][1]["device"])
        self.assertAlmostEqual(9.81, math.hypot(*(sent[1][1]["VT-105%s_m/s2" % axis] for axis in "XYZ")), places=2)
        self.assertNotEqual(sent[0][1], sent[1][1])
        self.assertAlmostEqual(simulate.PAUSE_S, sum(pauses))

    def test_stops_moving_when_readings_are_due(self):
        now = [0]

        def pause(seconds):
            now[0] += seconds
        simulate.move("SF1", lambda path, body: '{"watched": true}', '{"watched": true}', lambda: now[0], pause)
        self.assertAlmostEqual(simulate.PAUSE_S, now[0], delta=simulate.GAP_S)

    def test_stays_still_when_nobody_watches(self):
        for reply in ("", "no json", "[]", '{"saved": 1}', '{"watched": false}'):
            pauses = []
            simulate.move("SF1", None, reply, clock=lambda: 0, pause=pauses.append)
            self.assertEqual([simulate.PAUSE_S], pauses)

    def test_sends_the_request_with_its_key(self):
        self.assertEqual(("the reply", ("/v1/samples", "Bearer a-key", b"{}")), self.post(200))

    def test_downloads_firmware_with_its_key(self):
        self.assertEqual((b"a file", ("/v1/firmware/1.1.0", "Bearer a-key", b"")),
                         self.with_server(200, lambda url: simulate.download(url, "a-key", "1.1.0")))
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertIsNone(self.with_server(404, lambda url: simulate.download(url, "a-key", "1.1.0"))[0])

    def test_a_refusal_or_no_server_is_no_reply(self):
        with contextlib.redirect_stdout(io.StringIO()) as printed:
            self.assertEqual("", self.post(401)[0])
            self.assertEqual("", simulate.post("http://127.0.0.1:1", "a-key", "/v1/samples", "{}"))
        self.assertEqual(2, printed.getvalue().count("not sent, will retry"))


if __name__ == "__main__":
    unittest.main()
