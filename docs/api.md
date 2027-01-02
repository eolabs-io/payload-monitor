# Server API, version 1

The board (`app/core/messaging/upload.cpp`, `app/core/messaging/control.cpp`) and the server
(the `payload-monitor-ui` project) both follow this page.

Every request carries a key: `Authorization: Bearer <key>`. There are two keys:

- **device key**: built into the board; may only send readings and movements, and download firmware
- **admin key**: for people; may read readings, send commands and release firmware

Wrong or missing key: `401`. Anything malformed: `400` with a reason, and
nothing is saved. In both cases the board keeps its readings and tries again.
The board speaks HTTP/1.0 over TLS 1.2. It asks to keep the connection (`Connection: keep-alive`)
and uses it again if the reply has a `Content-Length`. If the server has hung up since, it
connects again and repeats the request.

## `POST /v1/samples` (device key)

```json
{
  "device": "SF1",
  "boot": "8f3a21c4",
  "firmware": {"version": "1.0.0", "on_trial": false, "problem": null},
  "status": {
    "state": "degraded", "problems": ["XT-107"], "network": "wired", "uptime_s": 1043, "clock_age_s": 42,
    "waiting": 1, "lost": 0, "sample_interval_s": 1, "send_interval_s": 10,
    "reset_causes": 4, "chip_degC": 41.198, "memory_free_min_bytes": 51200, "stack_free_min_bytes": 512
  },
  "samples": [
    {"id": "SF1-8f3a21c4-1042", "utc_ms": 1798135401007, "TT-101_degC": 23.437, "MT-104_%RH": null}
  ],
  "done": ["cmd-16"],
  "rejected": []
}
```

- `boot`: 8 hex digits chosen at random at each power-up.
- `firmware`: what the board runs, and how the last update went; see [Firmware](#firmware).
- `status`: the board as it is now; see [Status](#status).
- `samples`: oldest first, at most 20 from the board (the server accepts 100). It may
  be empty: the board also calls to collect commands.
- `id`: device, boot and a counter. The server ignores an id it already has,
  so sending twice is safe.
- Readings are named as in the log ([TAGS.md](TAGS.md)). A missing one is `null`.
- `done` and `rejected`: commands carried out or refused since the last reply.

Reply:

```json
{"saved": 1, "commands": [{"id": "cmd-17", "set_sample_interval_s": 10}], "watched": false}
```

- `saved`: how many readings in the request are now stored, including any that
  already were. The board forgets them only if this equals the number it sent.
- `commands`: at most 8, oldest first. Each is repeated in every reply until the
  board lists it in `done` or `rejected`.
- `watched`: whether someone is looking at how the board moves. If so, it sends
  [movements](#post-v1motion-device-key) until its next readings are due. Left out, it means no.

## `POST /v1/motion` (device key)

```json
{"device": "SF1", "VT-105X_m/s2": 0.118, "VT-105Y_m/s2": -0.049, "VT-105Z_m/s2": 9.806,
 "ST-106X_deg/s": 0.100, "ST-106Y_deg/s": -0.200, "ST-106Z_deg/s": 0.050}
```

How the board moves at this moment, to show at once. The server does not store it; the usual
readings have everything that is kept. Reply: `{"watched": true}`. The board sends the next
movement 50 ms after the reply, and stops when `watched` is not `true` or there is no reply.
It asks again with its next readings, so movements begin within one send interval.

## Status

| Name | Meaning |
|---|---|
| `state` | `ok`, or `degraded` if there is any problem |
| `problems` | tags of the instruments not working ([TAGS.md](TAGS.md)), and `clock` if it is not set or was last synced over an hour ago |
| `network` | the connection in use: `wired`, `wifi` (the backup) or `none` |
| `uptime_s` | time since power-up |
| `clock_age_s` | time since the clock was last synced, or `null` |
| `waiting` | readings not yet sent, including those in this request |
| `lost` | readings dropped since power-up because too many were waiting |
| `sample_interval_s`, `send_interval_s` | the settings in use |
| `reset_causes` | why the chip last restarted: the sum of the causes below, or 0 if it recorded none |
| `chip_degC` | temperature inside the RW612, or `null` |
| `memory_free_min_bytes` | the least free memory there has been since the last restart |
| `stack_free_min_bytes` | the least stack that any running task has had left, or `null`; the console names the task |

The server refuses the whole message if any field other than `state`, `problems`
and `network` is not a number or `null`.

Reset causes: 1 software, 2 processor lockup, 4 watchdog, 8 debugger, 16 code
watchdog, 32 tamper response, 64 the chip's internal reset line.

## Firmware

`update_firmware` tells the board to fetch a newer version. `size` is that of the file in
bytes. `done` means only that the board will try. It then:

1. waits until the server has seen `done`, because it forgets its commands when it restarts;
2. downloads the file. It sends no messages meanwhile, for up to 10 minutes;
3. sends the readings that came in, then restarts with the new firmware, and a new `boot`;
4. reports the new version with `on_trial` true. Once the server has answered that, it keeps
   the new firmware, and `on_trial` is false from then on.

If the new firmware gets no answer within 15 minutes, or restarts before that, the board goes
back to the old one. So an update has:

- **worked** when `version` is the new one and `on_trial` is false
- **failed** when `problem` says why, or when `boot` changes back to the old `version`

The server must not repeat an update that failed unless someone asks, or it would go on
forever. `problem` is `null` again after a restart, and once the server has seen `done` for
the next update. A message that still lists that command in `done` may show the older one.

## `POST /v1/firmware` (admin key)

The body is `build/update.bin`, as `application/octet-stream`. Reply:
`{"version": "1.1.0", "size": 1051579}`. The version is read from the file. Sending the same
file twice is safe; another file with the same version is refused with `409`. This only
stores it: boards update when told to.

## `GET /v1/firmware/<version>` (device key)

The file `build/update.bin` of that version, exactly `size` bytes, with status `200`; anything
else means there is none. **It contains the Wi-Fi password and the device key**, so never
serve it without checking the key.

## `GET /v1/status` (admin key)

`{"devices": [{"device": "SF1", "seen_utc_ms": 1798135402311, "state": "ok", ...}]}`: the latest status of
each board and when it arrived, by the server's clock.

A board cannot report that it is off, so the server changes `state` to
`offline` after 3 missed calls (at least 30 seconds, or 12 minutes during an update). It also
adds the last `firmware`, if the board sent any. The rest then shows how
it was when last heard.

## Commands

| Action | Value | At power-up |
|---|---|---|
| `set_sample_interval_s` | whole number, 1 to 3600 | 1 |
| `set_send_interval_s` | whole number, 1 to 3600 | 10 |
| `sample_now` | `true` | |
| `update_firmware` | `{"version": "1.1.0", "size": 1051579}` | |

A command may hold several actions. The board carries out all of them or, if
any is unknown or out of range, none. It forgets its settings when it loses
power, so when the server sees a new `boot` it sends the latest ones again.

## `POST /v1/commands` (admin key)

```json
{"device": "SF1", "set_sample_interval_s": 10}
```

Here `update_firmware` is only the version, such as `"1.1.0"`; the server adds the size. It
refuses a version it does not have, one that is not newer than what the board runs, and a
second update before the first has ended.

Reply: `{"id": "cmd-17"}` (real ids are random, so one is never used twice). The board collects it within one send interval.

## `GET /v1/commands?limit=20` (admin key)

`{"commands": [{"id": "cmd-17", "device": "SF1", "status": "waiting", "set_sample_interval_s": 10}]}`,
newest first. `status` is `waiting`, `done` or `rejected`. An update is instead `updating` once
the board has accepted it, and ends as `installed` or as `failed`, with a `problem`.

## `GET /v1/samples?limit=100` (admin key)

`{"samples": [...]}`, newest first, each as the board sent it. `limit` is 1 to 1000.
