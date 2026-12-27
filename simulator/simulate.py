#!/usr/bin/env python3
"""Run a pretend board that sends readings to payload-monitor-ui.

simulate.sh in that project builds the board's program and starts this.
"""
import contextlib
import json
import os
import secrets
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request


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


def post(url, key, body):
    """The reply to a message, or an empty string."""
    return (fetch(url + "/v1/samples", key, body.encode()) or b"").decode()


def download(url, key, version):
    """That firmware, or None."""
    return fetch(url + "/v1/firmware/" + version, key)


def main():
    program, url = sys.argv[1], sys.argv[2].rstrip("/")
    key = os.environ["PAYLOAD_MONITOR_DEVICE_KEY"]
    with contextlib.closing(SimulatedBoard(program, download=lambda version: download(url, key, version))) as board:
        while True:
            request = board.next_request()
            reply = post(url, key, request)
            print("sent", len(json.loads(request)["samples"]), "readings, reply:", reply or "none")
            board.receive(reply)
            time.sleep(2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
