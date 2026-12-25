"""Tests for payload_monitor_server.py, through real HTTP requests."""
import contextlib
import http.client
import json
import os
import socket
import tempfile
import threading
import unittest
from unittest import mock

import simulate
import payload_monitor_server

DEVICE_KEY = "device-key-for-tests-only"
ADMIN_KEY = "admin-key-for-tests-only"
BOOT = "8f3a21c4"
SIMULATOR = os.environ.get("SIMULATOR")


def sample(number, boot=BOOT, **readings):
    return dict({"id": "SF1-%s-%d" % (boot, number), "utc_ms": 1798135401007 + number, "TT-101_degC": 23.437},
                **readings)


def board_status(**changes):
    return dict({"state": "ok", "problems": [], "network": "wired", "uptime_s": 61, "clock_age_s": 42, "waiting": 1,
                 "lost": 0, "sample_interval_s": 1, "send_interval_s": 10}, **changes)


def upload(*samples, **changes):
    return dict({"device": "SF1", "boot": BOOT, "status": board_status(), "samples": list(samples), "done": [], "rejected": []}, **changes)


class ServerCase(unittest.TestCase):
    """Starts a server for each test."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.database = os.path.join(folder.name, "test.db")
        self.start()
        self.addCleanup(self.stop)

    def start(self):
        self.server = payload_monitor_server.make_server(
            "127.0.0.1", 0, self.database, DEVICE_KEY, ADMIN_KEY, quiet=True)
        self.thread = threading.Thread(target=self.server.serve_forever, args=(0.01,))
        self.thread.start()

    def stop(self):
        self.server.shutdown()
        self.thread.join()
        self.server.server_close()

    def request(self, method, path, body=None, key=ADMIN_KEY, headers=None):
        """Returns the status and the decoded reply."""
        connection = http.client.HTTPConnection("127.0.0.1", self.server.server_port, timeout=5)
        if body is not None and not isinstance(body, (bytes, str)):
            body = json.dumps(body)
        all_headers = {"Authorization": "Bearer " + key} if key is not None else {}
        all_headers.update(headers or {})
        connection.request(method, path, body, all_headers)
        response = connection.getresponse()
        result = response.status, json.loads(response.read().decode())
        connection.close()
        return result

    def send(self, body):
        return self.request("POST", "/v1/samples", body, DEVICE_KEY)

    def send_ok(self, body):
        status, reply = self.send(body)
        self.assertEqual(200, status, reply)
        return reply

    def command(self, **actions):
        status, reply = self.request("POST", "/v1/commands", dict({"device": "SF1"}, **actions))
        self.assertEqual(200, status, reply)
        return reply["id"]

    def stored(self, query=""):
        status, reply = self.request("GET", "/v1/samples" + query)
        self.assertEqual(200, status, reply)
        return reply["samples"]

    def devices(self, now=None):
        """The status of each board, as seen at `now`."""
        with mock.patch("time.time", return_value=now) if now else contextlib.nullcontext():
            status, reply = self.request("GET", "/v1/status")
        self.assertEqual(200, status, reply)
        return reply["devices"]

    def send_at(self, now, body):
        with mock.patch("time.time", return_value=now):
            return self.send_ok(body)

    def statuses(self):
        return {c["id"]: c["status"] for c in self.request("GET", "/v1/commands")[1]["commands"]}


class ServerTest(ServerCase):
    # Readings

    def test_saves_readings_as_they_were_sent(self):
        reading = sample(1, **{"MT-104_%RH": None, "VT-105X_m/s2": -0.049})
        self.assertEqual({"saved": 1, "commands": []}, self.send_ok(upload(reading)))
        self.assertEqual([reading], self.stored())

    def test_saves_each_reading_once(self):
        self.send_ok(upload(sample(1), sample(2)))
        self.assertEqual(2, self.send_ok(upload(sample(2), sample(3)))["saved"])
        self.assertEqual([3, 2, 1], [int(s["id"].rsplit("-", 1)[1]) for s in self.stored()])

    def test_accepts_a_request_without_readings(self):
        self.assertEqual({"saved": 0, "commands": []}, self.send_ok(upload()))

    def test_limits_how_many_readings_are_returned(self):
        self.send_ok(upload(*[sample(n) for n in range(100)]))
        self.assertEqual(100, len(self.stored()))
        self.assertEqual([sample(99), sample(98)], self.stored("?limit=2"))
        for bad in ("0", "1001", "-1", "x"):
            self.assertEqual(400, self.request("GET", "/v1/samples?limit=" + bad)[0], bad)
        self.assertEqual(100, len(self.stored("?limit=1000")))

    def test_readings_survive_a_restart(self):
        self.send_ok(upload(sample(1)))
        self.stop()
        self.start()
        self.assertEqual([sample(1)], self.stored())

    def test_refuses_malformed_uploads_whole(self):
        good = sample(1)
        bad_bodies = {
            "not JSON": "{", "nested too deeply": "[" * 100000, "huge number": json.dumps(upload(good)).replace(
                "23.437", "1" * 400), "not an object": [], "not text": b"\xff",
            "no device": {k: v for k, v in upload(good).items() if k != "device"},
            "bad device": upload(good, device="SF 1"), "device type": upload(good, device=1),
            "bad boot": upload(good, boot="8F3A21C4"), "boot type": upload(good, boot=None),
            "samples type": upload(good, samples={}), "sample type": upload(good, 5),
            "too many": upload(*[sample(n) for n in range(101)]),
            "id from another board": upload(good, dict(sample(2), id="SF2-8f3a21c4-2")),
            "id from another boot": upload(good, sample(2, boot="00000000")),
            "id without number": upload(good, dict(sample(2), id="SF1-8f3a21c4-")),
            "id type": upload(good, dict(sample(2), id=2)),
            "no time": upload(good, {"id": "SF1-8f3a21c4-2"}),
            "time type": upload(good, dict(sample(2), utc_ms=1.5)),
            "time true": upload(good, dict(sample(2), utc_ms=True)),
            "negative time": upload(good, dict(sample(2), utc_ms=-1)),
            "time too big": upload(good, dict(sample(2), utc_ms=2 ** 63)),
            "text reading": upload(good, sample(2, **{"PT-103_bar": "1"})),
            "true reading": upload(good, sample(2, **{"PT-103_bar": True})),
            "not a number": json.dumps(upload(good, sample(2, **{"PT-103_bar": float("nan")}))),
            "infinite": json.dumps(upload(good)).replace("23.437", "1e999"),
            "done type": upload(good, done="cmd-1"), "done item type": upload(good, done=[1]),
            "rejected type": upload(good, rejected=None),
            "no status": {k: v for k, v in upload(good).items() if k != "status"},
            "status type": upload(good, status=[]),
            "unknown state": upload(good, status=board_status(state="offline")),
            "problems type": upload(good, status=board_status(problems="XT-107")),
            "problem type": upload(good, status=board_status(problems=[1])),
            "unknown network": upload(good, status=board_status(network="5G")),
            "send interval too long": upload(good, status=board_status(send_interval_s=3601)),
            "send interval missing": upload(good, status={k: v for k, v in board_status().items()
                                                          if k != "send_interval_s"}),
            "text in status": upload(good, status=board_status(lost="none")),
            "status names a board": upload(good, status=board_status(device=2)),
            "status says when": upload(good, status=board_status(seen_utc_ms=2)),
        }
        for name, body in bad_bodies.items():
            with self.subTest(name):
                status, reply = self.send(body)
                self.assertEqual(400, status)
                self.assertTrue(reply["error"])
        self.assertEqual([], self.stored())
        self.assertEqual([], self.devices())

    # Status

    def test_shows_the_latest_status_of_each_board(self):
        poorly = board_status(state="degraded", problems=["XT-107"], clock_age_s=None)
        self.send_at(1000, upload())
        self.send_at(1010.5, upload(status=poorly))
        self.send_at(1011, upload(device="SF2"))
        self.assertEqual([dict(poorly, device="SF1", seen_utc_ms=1010500),
                          dict(board_status(), device="SF2", seen_utc_ms=1011000)], self.devices(1012))

    def test_the_status_survives_a_restart(self):
        self.send_at(1000, upload())
        self.stop()
        self.start()
        self.assertEqual("ok", self.devices(1001)[0]["state"])

    def test_a_silent_board_is_offline_until_it_calls_again(self):
        poorly = board_status(state="degraded", problems=["XT-107"], send_interval_s=20)
        self.send_at(1000, upload(status=poorly))
        self.assertEqual("degraded", self.devices(1060)[0]["state"])
        self.assertEqual(dict(poorly, state="offline", device="SF1", seen_utc_ms=1000000), self.devices(1060.1)[0])
        self.send_at(1070, upload())
        self.assertEqual("ok", self.devices(1071)[0]["state"])

    def test_a_fast_board_gets_30_seconds(self):
        self.send_at(1000, upload(status=board_status(send_interval_s=1)))
        self.assertEqual("ok", self.devices(1030)[0]["state"])
        self.assertEqual("offline", self.devices(1030.1)[0]["state"])

    def test_a_board_told_to_call_less_often_is_not_offline(self):
        self.command(set_send_interval_s=600)
        self.send_at(1000, upload())
        self.assertEqual("ok", self.devices(1700)[0]["state"])
        self.assertEqual("offline", self.devices(2801)[0]["state"])

    def test_the_newest_reading_is_first_even_if_it_arrived_first(self):
        self.send_ok(upload(sample(5)))
        self.send_ok(upload(sample(4)))
        self.assertEqual([sample(5), sample(4)], self.stored())

    # Keys

    def test_each_key_opens_only_its_own_doors(self):
        doors = [("POST", "/v1/samples", upload(), DEVICE_KEY),
                 ("GET", "/v1/samples", None, ADMIN_KEY),
                 ("POST", "/v1/commands", {"device": "SF1", "sample_now": True}, ADMIN_KEY),
                 ("GET", "/v1/commands", None, ADMIN_KEY)]
        for method, path, body, right_key in doors:
            for key in (DEVICE_KEY, ADMIN_KEY, "wrong", "", None, right_key + "x", "\u00e9"):
                with self.subTest(method + path, key=key):
                    headers = {"Authorization": "Bearer \u00e9".encode("latin-1")} if key == "\u00e9" else None
                    status, _ = self.request(method, path, body, None if headers else key, headers)
                    self.assertEqual(200 if key == right_key else 401, status)

    def test_the_key_must_be_a_bearer_token(self):
        for value in (ADMIN_KEY, "Basic " + ADMIN_KEY):
            self.assertEqual(401, self.request("GET", "/v1/samples", key=None, headers={"Authorization": value})[0])

    def test_needs_two_different_long_keys(self):
        for keys in (("", ADMIN_KEY), (DEVICE_KEY, "short"), (ADMIN_KEY, ADMIN_KEY)):
            with self.assertRaises(ValueError):
                payload_monitor_server.make_server("127.0.0.1", 0, ":memory:", *keys)

    # Commands

    def test_repeats_a_command_until_the_board_answers(self):
        first = self.command(set_sample_interval_s=10)
        second = self.command(sample_now=True)
        expected = [{"id": first, "set_sample_interval_s": 10}, {"id": second, "sample_now": True}]
        self.assertEqual(expected, self.send_ok(upload())["commands"])
        self.assertEqual(expected, self.send_ok(upload())["commands"])
        self.assertEqual({first: "waiting", second: "waiting"}, self.statuses())
        self.assertEqual([], self.send_ok(upload(done=[first], rejected=[second]))["commands"])
        self.assertEqual({first: "done", second: "rejected"}, self.statuses())

    def test_an_answer_is_final(self):
        first = self.command(sample_now=True)
        self.send_ok(upload(done=[first]))
        self.send_ok(upload(rejected=[first, "cmd-999", "nonsense"]))
        self.assertEqual({first: "done"}, self.statuses())

    def test_sends_at_most_eight_commands_oldest_first(self):
        ids = [self.command(sample_now=True) for _ in range(9)]
        self.assertEqual(ids[:8], [c["id"] for c in self.send_ok(upload())["commands"]])

    def test_commands_reach_only_their_own_board(self):
        command = self.command(sample_now=True)
        self.assertEqual([], self.send_ok(upload(device="SF2"))["commands"])
        self.send_ok(upload(device="SF2", done=[command]))
        self.assertEqual({command: "waiting"}, self.statuses())

    def test_refuses_commands_the_board_would_reject(self):
        bad_commands = [
            {}, {"set_sample_interval_s": 0}, {"set_sample_interval_s": 3601}, {"set_send_interval_s": 1.5},
            {"set_send_interval_s": True}, {"set_sample_interval_s": "5"}, {"sample_now": False}, {"sample_now": 1},
            {"open_valve": True}, {"sample_now": True, "set_send_interval_s": 0}, {"id": "x", "sample_now": True},
            {"device": "bad name", "sample_now": True}]
        for actions in bad_commands:
            with self.subTest(actions):
                body = dict({"device": "SF1"}, **actions)
                self.assertEqual(400, self.request("POST", "/v1/commands", body)[0])
        self.assertEqual({}, self.statuses())

    def test_accepts_the_whole_range_of_intervals(self):
        self.command(set_sample_interval_s=1, set_send_interval_s=3600)

    def test_restores_the_latest_settings_after_a_restart_of_the_board(self):
        done = [self.command(set_sample_interval_s=5, set_send_interval_s=20),
                self.command(set_sample_interval_s=10), self.command(sample_now=True)]
        refused = self.command(set_sample_interval_s=99)
        self.send_ok(upload(done=done, rejected=[refused]))
        self.assertEqual([], self.send_ok(upload())["commands"])
        commands = self.send_ok(upload(boot="00000001"))["commands"]
        self.assertEqual(1, len(commands))
        self.assertEqual((10, 20), (commands[0]["set_sample_interval_s"], commands[0]["set_send_interval_s"]))
        self.assertNotIn("sample_now", commands[0])
        self.assertEqual(commands, self.send_ok(upload(boot="00000001"))["commands"])

    def test_a_waiting_change_beats_the_restored_settings(self):
        self.send_ok(upload(done=[self.command(set_sample_interval_s=5)]))
        self.command(set_sample_interval_s=7)
        commands = self.send_ok(upload(boot="00000001"))["commands"]
        self.assertEqual(7, commands[-1]["set_sample_interval_s"])

    def test_a_board_that_keeps_restarting_is_sent_its_settings_once(self):
        self.send_ok(upload(done=[self.command(set_sample_interval_s=5)]))
        for boot in ("00000001", "00000002", "00000003"):
            commands = self.send_ok(upload(boot=boot))["commands"]
            self.assertEqual([5], [c["set_sample_interval_s"] for c in commands])

    def test_command_ids_are_not_reused_by_a_new_database(self):
        first = self.command(sample_now=True)
        self.stop()
        self.database += "2"
        self.start()
        self.assertNotEqual(first, self.command(sample_now=True))

    def test_lists_the_newest_commands_first(self):
        first, second = self.command(set_send_interval_s=5), self.command(sample_now=True)
        self.assertEqual(
            {"commands": [{"id": second, "device": "SF1", "status": "waiting", "sample_now": True},
                          {"id": first, "device": "SF1", "status": "waiting", "set_send_interval_s": 5}]},
            self.request("GET", "/v1/commands")[1])
        self.assertEqual(1, len(self.request("GET", "/v1/commands?limit=1")[1]["commands"]))

    # HTTP

    def test_unknown_addresses(self):
        for method, path in (("GET", "/"), ("POST", "/v1/other"), ("GET", "/v1/samples/1")):
            self.assertEqual(404, self.request(method, path, "" if method == "POST" else None)[0])

    def test_refuses_a_body_that_is_too_big_without_reading_it(self):
        headers = {"Content-Length": str(300 * 1024)}
        self.assertEqual(413, self.request("POST", "/v1/samples", "", DEVICE_KEY, headers)[0])

    def test_a_refused_body_is_never_taken_for_another_request(self):
        hidden = "GET /v1/other HTTP/1.1\r\n\r\n"
        with socket.create_connection(("127.0.0.1", self.server.server_port), timeout=5) as raw:
            raw.sendall(("POST /v1/samples HTTP/1.1\r\nContent-Length: 999999\r\n\r\n" + hidden).encode())
            raw.shutdown(socket.SHUT_WR)
            reply = b""
            with contextlib.suppress(ConnectionResetError):
                while True:
                    part = raw.recv(4096)
                    if not part:
                        break
                    reply += part
        self.assertEqual(1, reply.count(b"HTTP/1.1 "), reply)

    def test_refuses_a_body_of_unknown_size(self):
        for size in ("x", "-1"):
            self.assertEqual(411, self.request("POST", "/v1/samples", "", DEVICE_KEY, {"Content-Length": size})[0])

    def test_one_connection_can_carry_many_requests(self):
        connection = http.client.HTTPConnection("127.0.0.1", self.server.server_port, timeout=5)
        for number in range(3):
            connection.request("POST", "/v1/samples", json.dumps(upload(sample(number))),
                               {"Authorization": "Bearer " + DEVICE_KEY})
            first_socket = connection.sock if number == 0 else first_socket
            response = connection.getresponse()
            response.read()
            self.assertEqual(200, response.status)
            self.assertIs(first_socket, connection.sock)
        connection.close()
        self.assertEqual(3, len(self.stored()))

    def test_a_connection_dropped_part_way_saves_nothing(self):
        body = json.dumps(upload(sample(1)))
        head = "POST /v1/samples HTTP/1.1\r\nAuthorization: Bearer %s\r\nContent-Length: %d\r\n\r\n"
        with socket.create_connection(("127.0.0.1", self.server.server_port), timeout=5) as raw:
            raw.sendall((head % (DEVICE_KEY, len(body)) + body[:40]).encode())
            raw.shutdown(socket.SHUT_WR)
            raw.recv(1000)
        self.assertEqual([], self.stored())


@unittest.skipUnless(SIMULATOR, "test.sh builds the simulator and sets SIMULATOR")
class BoardAndServerTest(ServerCase):
    """The board's real message code against the real server."""

    def setUp(self):
        super().setUp()
        self.start_board(BOOT)

    def start_board(self, boot):
        self.board = simulate.SimulatedBoard(SIMULATOR, boot=boot, utc_ms=1798070400000)
        self.addCleanup(self.board.close)

    def exchange(self, lose_reply=False):
        """One request from the board. Returns what it sent."""
        body = self.board.next_request()
        status, reply = self.send(body)
        self.assertEqual(200, status, reply)
        self.board.receive("" if lose_reply else json.dumps(reply))
        return json.loads(body)

    def times(self):
        return sorted((s["utc_ms"] - 1798070400000) // 1000 for s in self.stored("?limit=1000"))

    def test_readings_arrive(self):
        self.exchange()
        self.assertEqual(list(range(10)), self.times())
        latest = self.stored()[0]
        self.assertEqual(23.09, latest["TT-101_degC"])
        self.assertIsNone(latest["XT-107X_uT"])

    def test_the_status_arrives(self):
        self.exchange()
        status = self.devices()[0]
        self.assertEqual(("degraded", ["XT-107"], "wired"), (status["state"], status["problems"], status["network"]))
        self.assertEqual((9, 10, 0), (status["uptime_s"], status["waiting"], status["lost"]))

    def test_a_lost_reply_causes_no_gaps_or_repeats(self):
        self.exchange(lose_reply=True)
        self.assertEqual(20, len(self.exchange()["samples"]))
        self.exchange()
        self.assertEqual(list(range(30)), self.times())

    def test_commands_are_carried_out_and_confirmed(self):
        slower = self.command(set_sample_interval_s=10)
        now = self.command(sample_now=True)
        self.exchange()
        self.assertEqual("waiting", self.statuses()[slower])
        sent = self.exchange()
        self.assertEqual([slower, now], sent["done"])
        self.assertEqual({slower: "done", now: "done"}, self.statuses())
        self.assertEqual(2, len(sent["samples"]))  # the extra one, and one in 10 seconds
        self.assertEqual([], self.exchange()["done"])

    def test_settings_come_back_after_a_restart(self):
        self.command(set_sample_interval_s=10)
        self.exchange()
        self.exchange()
        self.start_board("00000001")
        self.assertEqual(10, len(self.exchange()["samples"]))
        self.assertEqual(1, len(self.exchange()["samples"]))


if __name__ == "__main__":
    unittest.main()
