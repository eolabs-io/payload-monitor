# Server API, version 1

The board (`src/upload.c`, `src/control.c`) and the server
(`server/starfall_server.py`) both follow this page.

Every request carries a key: `Authorization: Bearer <key>`. There are two keys:

- **device key**: built into the board; may only send readings
- **admin key**: for people; may read readings and send commands

Wrong or missing key: `401`. Anything malformed: `400` with a reason, and
nothing is saved. In both cases the board keeps its readings and tries again.

## `POST /v1/samples` (device key)

```json
{
  "device": "SF1",
  "boot": "8f3a21c4",
  "samples": [
    {"id": "SF1-8f3a21c4-1042", "utc_ms": 1798135401007, "TT-101_degC": 23.437, "MT-104_%RH": null}
  ],
  "done": ["cmd-16"],
  "rejected": []
}
```

- `boot`: 8 hex digits chosen at random at each power-up.
- `samples`: oldest first, at most 20 from the board (the server accepts 100). It may
  be empty: the board also calls to collect commands.
- `id`: device, boot and a counter. The server ignores an id it already has,
  so sending twice is safe.
- Readings are named as in the log ([TAGS.md](../TAGS.md)). A missing one is `null`.
- `done` and `rejected`: commands carried out or refused since the last reply.

Reply:

```json
{"saved": 1, "commands": [{"id": "cmd-17", "set_sample_interval_s": 10}]}
```

- `saved`: how many readings in the request are now stored, including any that
  already were. The board forgets them only if this equals the number it sent.
- `commands`: at most 8, oldest first. Each is repeated in every reply until the
  board lists it in `done` or `rejected`.

## Commands

| Action | Value | At power-up |
|---|---|---|
| `set_sample_interval_s` | whole number, 1 to 3600 | 1 |
| `set_send_interval_s` | whole number, 1 to 3600 | 10 |
| `sample_now` | `true` | |

A command may hold several actions. The board carries out all of them or, if
any is unknown or out of range, none. It forgets its settings when it loses
power, so when the server sees a new `boot` it sends the latest ones again.

## `POST /v1/commands` (admin key)

```json
{"device": "SF1", "set_sample_interval_s": 10}
```

Reply: `{"id": "cmd-17"}` (real ids are random, so one is never used twice). The board collects it within one send interval.

## `GET /v1/commands?limit=20` (admin key)

`{"commands": [{"id": "cmd-17", "device": "SF1", "status": "waiting", "set_sample_interval_s": 10}]}`,
newest first. `status` is `waiting`, `done` or `rejected`.

## `GET /v1/samples?limit=100` (admin key)

`{"samples": [...]}`, newest first, each as the board sent it. `limit` is 1 to 1000.
