# Local launcher HTTP API

[serve.py](../tools/local/serve.py) listens on the printed loopback URL, normally `http://127.0.0.1:54614`. Use the exact host and port. The [static export](WORKFLOWS.md) has no lobby endpoint.

## GET resources

`GET /` returns the menu HTML. [site_files.py](../web/solo/site_files.py) lists the exact paths for scripts, maps, audio and the compiled game. For example, `GET /game.wasm` returns binary WebAssembly with type `application/wasm`. Both builds serve registered [browser sprites](CONTENT.md) at `/sprites/<filename>.png`. The launcher adds Desert, the walkthrough diagram and `/lobby.js`. There is no account login. Unknown paths, query strings appended to listed paths and mismatched Host headers return 404.

## POST /lobby

Send a JSON object with string values, a body length of 1–1024 bytes and media type `application/json`. Host must match the listener and Origin must be its exact HTTP origin. The browser supplies both when calling from the launcher. There is no account password. Treat an invite code as permission to enter an open private room and keep the returned membership token private.

| action | Required fields besides action | Effect |
| --- | --- | --- |
| create | mode | Create a private room and become host. |
| quick | mode | Join the oldest open public room for that mode or open one. |
| join | code | Enter an open private room. Mode comes from the room. |
| poll | code, token | Refresh membership and read the roster. |
| lock | code, token | Private host only, with at least two members. Close admission. |
| leave | code, token | Remove this membership and return `{}`. |

Use `squads` or `rogues` for mode. The first three actions accept an optional name. The server trims whitespace, keeps the first 20 characters and uses `Survivor` for blank or missing names.

### Example private room

Run against the launcher, substituting its port if needed.

```sh
base=http://127.0.0.1:54614
curl -sS "$base/lobby" -H "Origin: $base" -H 'Content-Type: application/json' \
  --data '{"action":"create","mode":"squads","name":"Ada"}'
```

A 200 response contains the calling member's token. The identifiers below are placeholders.

```json
{"code":"ROOM_CODE","token":"MEMBER_TOKEN","mode":"squads","private":true,
 "members":["Ada"],"host":true,"locked":false,"cpus":15,"countdown":null,"practice":false}
```

Use the actual identifiers in the next request body.

```json
{"action":"poll","code":"ROOM_CODE","token":"MEMBER_TOKEN"}
```

The [client](../tools/local/lobby.js) schedules another poll after one second. Membership expires after 15 seconds without refresh. The response lists display names in join order. `host` refers to the caller, `cpus` counts vacant slots and `countdown` is null or whole seconds rounded up. `practice` allows a lone public member to leave for CPU play after 30 seconds. See [roster rules](player-menu-and-online.md).

Invalid JSON or lobby validation errors return 400, for example `{"error":"Session expired. Rejoin the lobby."}`. The HTTP handler sends HTML errors for rejected path, Host, Origin or media type (403) and missing, zero or oversized numeric content length (413). Check status before decoding.
