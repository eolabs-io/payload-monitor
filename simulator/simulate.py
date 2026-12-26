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
import time
import urllib.error
import urllib.request


class SimulatedBoard:
    """The board's real message code, running as a program on this computer."""

    def __init__(self, program, device="SF1", boot=None, utc_ms=None):
        boot = boot or secrets.token_hex(4)
        utc_ms = utc_ms or int(time.time() * 1000)
        self._process = subprocess.Popen(
            [program, device, boot, str(utc_ms)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, universal_newlines=True)

    def next_request(self):
        return self._process.stdout.readline().strip()

    def receive(self, reply):
        self._process.stdin.write(reply.replace("\n", " ") + "\n")
        self._process.stdin.flush()

    def close(self):
        if self._process.stdin.closed:
            return
        self._process.stdin.close()
        self._process.wait()
        self._process.stdout.close()


def post(url, key, body):
    """The reply, or an empty string if there was none worth reading."""
    request = urllib.request.Request(
        url + "/v1/samples", data=body.encode(),
        headers={"Authorization": "Bearer " + key, "Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            return response.read().decode()
    except (urllib.error.URLError, OSError) as error:
        print("not sent, will retry:", error)
        return ""


def main():
    program, url = sys.argv[1], sys.argv[2].rstrip("/")
    key = os.environ["PAYLOAD_MONITOR_DEVICE_KEY"]
    with contextlib.closing(SimulatedBoard(program)) as board:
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
