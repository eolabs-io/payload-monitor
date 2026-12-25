#!/usr/bin/env python3
"""Receives readings from payload monitor boards and passes commands back to them.

docs/api.md describes the messages. Start it with ./server/run_server.sh. It
speaks plain HTTP: on a public server, put an HTTPS proxy in front of it.
"""
import contextlib
import hmac
import json
import os
import re
import secrets
import socketserver
import sqlite3
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

MAX_BODY_BYTES = 256 * 1024
MAX_SAMPLES_PER_UPLOAD = 100
MAX_COMMANDS_PER_REPLY = 8
MAX_LIMIT = 1000
MAX_INTERVAL_S = 3600
MIN_KEY_LENGTH = 16
MISSED_CALLS = 3  # a board that misses this many is offline
MIN_SILENCE_S = 30  # however often it calls
SETTINGS = ("set_sample_interval_s", "set_send_interval_s")

SCHEMA = """
CREATE TABLE IF NOT EXISTS samples (
    id TEXT PRIMARY KEY, utc_ms INTEGER NOT NULL, json TEXT NOT NULL);
CREATE INDEX IF NOT EXISTS samples_by_time ON samples (utc_ms);
CREATE TABLE IF NOT EXISTS commands (
    number INTEGER PRIMARY KEY, id TEXT NOT NULL UNIQUE, device TEXT NOT NULL,
    actions TEXT NOT NULL, status TEXT NOT NULL DEFAULT 'waiting');
CREATE TABLE IF NOT EXISTS devices (device TEXT PRIMARY KEY, boot TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS statuses (
    device TEXT PRIMARY KEY, seen_utc_ms INTEGER NOT NULL, json TEXT NOT NULL);
"""


class RequestError(Exception):
    """A request we refuse, with the HTTP status to answer."""

    def __init__(self, status, reason):
        super().__init__(reason)
        self.status = status


def require(condition, reason):
    if not condition:
        raise RequestError(400, reason)


# Checking what comes in

def parse_object(body):
    try:
        value = json.loads(body.decode())
    except (ValueError, RecursionError):
        raise RequestError(400, "the body is not valid JSON") from None
    require(isinstance(value, dict), "the body must be a JSON object")
    return value


def matches(pattern, value):
    return isinstance(value, str) and re.fullmatch(pattern, value) is not None


def check_device(message):
    require(matches("[A-Za-z0-9]{1,16}", message.get("device")), "device must be 1 to 16 letters or digits")


def is_reading(value):
    """null, or a number that is not infinite or NaN."""
    return value is None or (type(value) in (int, float) and abs(value) < 1e300)


def check_sample(sample, id_pattern):
    require(isinstance(sample, dict), "each sample must be an object")
    require(matches(id_pattern, sample.get("id")), "a sample id must be device-boot-number")
    utc_ms = sample.get("utc_ms")
    require(type(utc_ms) is int and 0 <= utc_ms < 2 ** 63, "utc_ms must be a whole number")
    for name, value in sample.items():
        require(name == "id" or is_reading(value), "%s must be a number or null" % name)


def is_list_of(kind, value):
    return isinstance(value, list) and all(isinstance(item, kind) for item in value)


def is_interval(value):
    return type(value) is int and 1 <= value <= MAX_INTERVAL_S


def check_status(status):
    require(isinstance(status, dict), "status must be an object")
    numbers = dict(status)
    require(numbers.pop("state", None) in ("ok", "degraded"), "state must be ok or degraded")
    require(is_list_of(str, numbers.pop("problems", None)), "problems must be a list of names")
    require(numbers.pop("network", None) in ("none", "wired", "wifi"), "network must be none, wired or wifi")
    require(is_interval(numbers.get("send_interval_s")), "send_interval_s must be 1 to %d" % MAX_INTERVAL_S)
    for name, value in numbers.items():
        require(name not in ("device", "seen_utc_ms"), "%s is for the server to fill in" % name)
        require(is_reading(value), "%s must be a number or null" % name)


def parse_upload(body):
    upload = parse_object(body)
    check_device(upload)
    require(matches("[0-9a-f]{8}", upload.get("boot")), "boot must be 8 hex digits")
    check_status(upload.get("status"))
    samples = upload.get("samples")
    require(isinstance(samples, list) and len(samples) <= MAX_SAMPLES_PER_UPLOAD,
            "samples must be a list of at most %d" % MAX_SAMPLES_PER_UPLOAD)
    for sample in samples:
        check_sample(sample, "%s-%s-[0-9]{1,10}" % (upload["device"], upload["boot"]))
    for name in ("done", "rejected"):
        require(is_list_of(str, upload.get(name)), "%s must be a list of command ids" % name)
    return upload


def is_action(name, value):
    if name in SETTINGS:
        return is_interval(value)
    return name == "sample_now" and value is True


def parse_command(body):
    """Returns the device and what it should do."""
    command = parse_object(body)
    check_device(command)
    device = command.pop("device")
    require(command, "the command has no action")
    for name, value in command.items():
        require(is_action(name, value), "%s is unknown or its value is not allowed" % name)
    return device, command


def parse_limit(query, default):
    text = parse_qs(query).get("limit", [str(default)])[0]
    require(matches("[0-9]{1,4}", text) and 1 <= int(text) <= MAX_LIMIT, "limit must be 1 to %d" % MAX_LIMIT)
    return int(text)


# Storing

class Store:
    """The database. Each method is one all-or-nothing change, one at a time."""

    def __init__(self, path):
        self._lock = threading.Lock()
        self._db = sqlite3.connect(path, check_same_thread=False)
        self._db.executescript(SCHEMA)

    def close(self):
        with self._lock:
            self._db.close()

    @contextlib.contextmanager
    def _transaction(self):
        with self._lock, self._db:
            yield self._db

    def save_upload(self, upload):
        """Returns the commands the board should carry out."""
        device = upload["device"]
        with self._transaction() as db:
            db.executemany("INSERT OR IGNORE INTO samples VALUES (?, ?, ?)",
                           [(s["id"], s["utc_ms"], json.dumps(s)) for s in upload["samples"]])
            for status in ("done", "rejected"):
                db.executemany("UPDATE commands SET status = ? WHERE id = ? AND device = ? AND status = 'waiting'",
                               [(status, command_id, device) for command_id in upload[status]])
            db.execute("INSERT OR REPLACE INTO statuses VALUES (?, ?, ?)",
                       (device, int(time.time() * 1000), json.dumps(upload["status"])))
            self._note_boot(db, device, upload["boot"])
            rows = db.execute("SELECT id, actions FROM commands WHERE device = ? AND status = 'waiting' "
                              "ORDER BY number LIMIT ?", (device, MAX_COMMANDS_PER_REPLY))
            return [dict(id=command_id, **json.loads(actions)) for command_id, actions in rows]

    def _note_boot(self, db, device, boot):
        """A board that lost power lost its settings, so queue them again."""
        known = db.execute("SELECT boot FROM devices WHERE device = ?", (device,)).fetchone()
        db.execute("INSERT OR REPLACE INTO devices VALUES (?, ?)", (device, boot))
        if known is not None and known[0] != boot:
            wanted = self._settings(db, device, ("done", "waiting"))
            if wanted != self._settings(db, device, ("waiting",)):
                self._add_command(db, device, wanted)

    @staticmethod
    def _settings(db, device, statuses):
        """The latest value of each setting among commands with these statuses."""
        settings = {}
        for actions, status in db.execute(
                "SELECT actions, status FROM commands WHERE device = ? ORDER BY number", (device,)):
            if status in statuses:
                settings.update(json.loads(actions))
        return {name: settings[name] for name in SETTINGS if name in settings}

    @staticmethod
    def _add_command(db, device, actions):
        # Random, so a new database never reuses an id that a board remembers.
        command_id = "cmd-" + secrets.token_hex(8)
        db.execute("INSERT INTO commands (id, device, actions) VALUES (?, ?, ?)",
                   (command_id, device, json.dumps(actions)))
        return command_id

    def add_command(self, device, actions):
        with self._transaction() as db:
            return self._add_command(db, device, actions)

    def latest_samples(self, limit):
        with self._transaction() as db:
            rows = db.execute("SELECT json FROM samples ORDER BY utc_ms DESC, rowid DESC LIMIT ?", (limit,))
            return [json.loads(text) for text, in rows]

    def statuses(self):
        """The latest status of every board, which is offline if it has gone quiet."""
        now_ms = time.time() * 1000
        with self._transaction() as db:
            rows = db.execute("SELECT device, seen_utc_ms, json FROM statuses ORDER BY device").fetchall()
            found = [dict(json.loads(text), device=device, seen_utc_ms=seen) for device, seen, text in rows]
            for status in found:
                if now_ms - status["seen_utc_ms"] > 1000 * self._longest_silence_s(db, status):
                    status["state"] = "offline"
            return found

    def _longest_silence_s(self, db, status):
        # It may have been told to call less often since it wrote this status.
        told = self._settings(db, status["device"], ("waiting",)).get("set_send_interval_s", 0)
        return max(MIN_SILENCE_S, MISSED_CALLS * max(told, status["send_interval_s"]))

    def latest_commands(self, limit):
        with self._transaction() as db:
            rows = db.execute("SELECT id, device, status, actions FROM commands ORDER BY number DESC LIMIT ?",
                              (limit,))
            return [dict(id=command_id, device=device, status=status, **json.loads(actions))
                    for command_id, device, status, actions in rows]


# What each address does: takes the store, the body and the query; returns the reply

def post_samples(store, body, _query):
    upload = parse_upload(body)
    commands = store.save_upload(upload)
    return {"saved": len(upload["samples"]), "commands": commands}


def get_samples(store, _body, query):
    return {"samples": store.latest_samples(parse_limit(query, 100))}


def get_status(store, _body, _query):
    return {"devices": store.statuses()}


def post_command(store, body, _query):
    return {"id": store.add_command(*parse_command(body))}


def get_commands(store, _body, query):
    return {"commands": store.latest_commands(parse_limit(query, 20))}


ROUTES = {
    ("POST", "/v1/samples"): ("device", post_samples),
    ("GET", "/v1/samples"): ("admin", get_samples),
    ("GET", "/v1/status"): ("admin", get_status),
    ("POST", "/v1/commands"): ("admin", post_command),
    ("GET", "/v1/commands"): ("admin", get_commands),
}


# HTTP

class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"  # keeps the connection open between requests
    timeout = 60  # seconds before a silent connection is closed
    wbufsize = -1  # send the headers and body together

    def _handle(self):
        try:
            status, reply = 200, self._answer(self._read_body())
        except RequestError as error:
            status, reply = error.status, {"error": str(error)}
        content = json.dumps(reply).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(content)))
        if self.close_connection:
            self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(content)

    do_GET = _handle
    do_POST = _handle

    def _read_body(self):
        length = self.headers.get("Content-Length", "0" if self.command == "GET" else "")
        problem = None
        if not matches("[0-9]+", length):
            problem = RequestError(411, "Content-Length is missing or wrong")
        elif len(length) > 9 or int(length) > MAX_BODY_BYTES:
            problem = RequestError(413, "the body is too big")
        if problem:
            self.close_connection = True  # the body was left unread
            raise problem
        body = self.rfile.read(int(length))
        if len(body) < int(length):
            raise RequestError(400, "the body was cut short")
        return body

    def _answer(self, body):
        address = urlsplit(self.path)
        route = ROUTES.get((self.command, address.path))
        if route is None:
            raise RequestError(404, "no such address")
        key_name, action = route
        expected = "Bearer " + self.server.keys[key_name]
        given = self.headers.get("Authorization", "")
        # Takes the same time however much of a guessed key is right.
        if not hmac.compare_digest(given.encode("utf-8", "replace"), expected.encode()):
            raise RequestError(401, "wrong or missing key")
        return action(self.server.store, body, address.query)

    def log_message(self, *args):
        if not self.server.quiet:
            super().log_message(*args)


class PayloadMonitorServer(ThreadingHTTPServer):
    def __init__(self, address, store, keys, quiet):
        self.store, self.keys, self.quiet = store, keys, quiet
        super().__init__(address, Handler)

    def server_bind(self):
        # HTTPServer also looks up this computer's name, which can take 35
        # seconds and is never used.
        socketserver.TCPServer.server_bind(self)
        self.server_name, self.server_port = self.server_address[:2]

    def server_close(self):
        super().server_close()
        self.store.close()


def make_server(host, port, database, device_key, admin_key, quiet=False):
    if min(len(device_key), len(admin_key)) < MIN_KEY_LENGTH or device_key == admin_key:
        raise ValueError("needs two different keys of at least %d characters" % MIN_KEY_LENGTH)
    return PayloadMonitorServer((host, port), Store(database), {"device": device_key, "admin": admin_key}, quiet)


def main():
    host = os.environ.get("PAYLOAD_MONITOR_HOST", "127.0.0.1")  # this computer only
    port = int(os.environ.get("PAYLOAD_MONITOR_PORT", "8080"))
    server = make_server(host, port, os.environ.get("PAYLOAD_MONITOR_DATABASE", "payload_monitor.db"),
                         os.environ.get("PAYLOAD_MONITOR_DEVICE_KEY", ""),
                         os.environ.get("PAYLOAD_MONITOR_ADMIN_KEY", ""))
    print("Listening on http://%s:%d" % (host, port), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
