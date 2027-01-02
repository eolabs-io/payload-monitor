#!/usr/bin/env python3
"""Run a pretend board that sends readings to payload-monitor-ui.

simulate.sh in that project builds the board's program and starts this.
"""
import contextlib
import json
import math
import os
import secrets
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

PAUSE_S = 2  # between messages with readings
GAP_S = 0.1  # between movements


class SimulatedBoard:
    """The board's real message code, running as a program on this computer.

    download(version) returns new firmware, or None if there is none."""

    def __init__(self, program, device="SF1", boot=None, utc_ms=None, download=lambda version: None):
        self._download = download
        boot = boot or secrets.token_hex(4)
        utc_ms = utc_ms or int(time.time() * 1000)
        self._process = subprocess.Popen(
            [program, device, boot, str(utc_ms)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, universal_newlines=True)

    def next_request(self):
        line = self._process.stdout.readline().strip()
        while line.startswith("DOWNLOAD "):
            self._send_file(line.split()[1])
            line = self._process.stdout.readline().strip()
        return line

    def _send_file(self, version):
        """The board reads the name of a file, or an empty line."""
        content = self._download(version)
        with tempfile.NamedTemporaryFile() as file:
            file.write(content or b"")
            file.flush()
            self.receive("" if content is None else file.name)
            self._process.stdout.readline()  # it has read the file

    def receive(self, reply):
        self._process.stdin.write(reply.replace("\n", " ") + "\n")
        self._process.stdin.flush()

    def close(self):
        if self._process.stdin.closed:
            return
        self._process.stdin.close()
        self._process.wait()
        self._process.stdout.close()


def fetch(url, key, body=None):
    """The reply, or None if there was none worth reading. Posts the body, if any."""
    request = urllib.request.Request(
        url, data=body,
        headers={"Authorization": "Bearer " + key, "Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            return response.read()
    except (urllib.error.URLError, OSError) as error:
        print("not sent, will retry:", error)
        return None


def post(url, key, path, body):
    """The reply to a message, or an empty string."""
    return (fetch(url + path, key, body.encode()) or b"").decode()


def download(url, key, version):
    """That firmware, or None."""
    return fetch(url + "/v1/firmware/" + version, key)


def is_watched(reply):
    """Whether the server asks for movements."""
    try:
        return json.loads(reply)["watched"] is True
    except (ValueError, KeyError, TypeError):
        return False


def movement(device, now_s):
    """A board that someone rocks to and fro and from side to side."""
    across, along = 0.6 * math.sin(now_s), 0.4 * math.sin(now_s * 1.7)
    return json.dumps({
        "device": device,
        "VT-105X_m/s2": round(9.81 * math.sin(across), 3),
        "VT-105Y_m/s2": round(9.81 * math.cos(across) * math.sin(along), 3),
        "VT-105Z_m/s2": round(9.81 * math.cos(across) * math.cos(along), 3),
        "ST-106X_deg/s": round(math.degrees(0.68 * math.cos(now_s * 1.7)), 3),
        "ST-106Y_deg/s": round(math.degrees(-0.6 * math.cos(now_s)), 3),
        "ST-106Z_deg/s": 0})


def move(device, send, reply, clock, pause):
    """Waits until the next readings are due. Sends movements meanwhile, if the last reply asks for them."""
    start = clock()
    while is_watched(reply) and clock() - start < PAUSE_S:
        reply = send("/v1/motion", movement(device, clock()))
        pause(GAP_S)
    left = PAUSE_S - (clock() - start)
    if left > 0:
        pause(left)


def main():
    program, url = sys.argv[1], sys.argv[2].rstrip("/")
    key = os.environ["PAYLOAD_MONITOR_DEVICE_KEY"]

    def send(path, body):
        return post(url, key, path, body)
    with contextlib.closing(SimulatedBoard(program, download=lambda version: download(url, key, version))) as board:
        while True:
            request = board.next_request()
            reply = send("/v1/samples", request)
            print("sent", len(json.loads(request)["samples"]), "readings, reply:", reply or "none")
            board.receive(reply)
            move(json.loads(request)["device"], send, reply, time.monotonic, time.sleep)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
