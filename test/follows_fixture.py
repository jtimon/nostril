"""Independent loopback NIP-02 preview fixture; never contacts external relays."""
import asyncio
import json
import pathlib
import signal
import sys

import websockets
from websockets.legacy.server import serve


async def main():
    port_file, event_file = map(pathlib.Path, sys.argv[1:])
    stopped = asyncio.Event()
    asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, stopped.set)

    async def handler(socket, path):
        previous = None
        try:
            async for raw in socket:
                command = json.loads(raw)
                if command[0] == "REQ" and command[1] == "local":
                    assert command[2]["kinds"] == [1]
                    await socket.send('["EOSE","local"]')
                elif command[0] == "REQ":
                    _, subscription, query = command
                    assert subscription.startswith("follows-")
                    assert set(query) == {"kinds", "authors", "limit"}
                    assert query["kinds"] == [3] and query["limit"] == 1
                    assert len(query["authors"]) == 1 and len(query["authors"][0]) == 64
                    pathlib.Path(str(port_file) + ".queried").write_text(subscription)
                    events = [json.loads(line) for line in event_file.read_text().splitlines()]
                    if path == "/closed":
                        await socket.send(json.dumps(["CLOSED", subscription, "restricted: fixture policy"]))
                        continue
                    if path == "/empty":
                        await socket.send(json.dumps(["EOSE", subscription]))
                        continue
                    if path == "/invalid":
                        await socket.send(json.dumps(["EVENT", subscription, {}]))
                        await socket.send(json.dumps(["EOSE", subscription]))
                        continue
                    if path == "/stale" and previous is None:
                        previous = subscription
                        await socket.send(json.dumps(["EVENT", subscription, events[0]]))
                        continue
                    if path == "/stale":
                        await socket.send(json.dumps(["EVENT", previous, events[-1]]))
                        await socket.send(json.dumps(["EOSE", previous]))
                    if path in ("/timeout", "/disconnect", "/wrong-eose"):
                        await socket.send(json.dumps(["EVENT", subscription, events[0]]))
                        if path == "/disconnect":
                            socket.transport.abort()  # network loss before EOSE
                        if path == "/wrong-eose":
                            await socket.send('["EOSE","unrelated"]')
                        continue
                    # Deliberately return wrong subscriptions and too many
                    # replaceable versions; the client validates and orders them.
                    await socket.send(json.dumps(["EVENT", "unrelated", events[-1]]))
                    batch = events[:-1] if len(events) > 1 else events
                    for event in reversed(batch):
                        wire = json.dumps(["EVENT", subscription, event])
                        await socket.send([wire[:20], wire[20:]])
                    await socket.send(json.dumps(["EOSE", subscription]))
                    if len(events) > 1:
                        await socket.send(json.dumps(["EVENT", subscription, events[-1]]))
                elif command[0] == "CLOSE":
                    if command[1].startswith("follows-"):
                        pathlib.Path(str(port_file) + ".closed").write_text(command[1])
                elif command[0] == "EVENT":
                    event = command[1]
                    if event["kind"] == 3:
                        pathlib.Path(str(port_file) + ".published-follows").write_text(raw)
                    assert event["kind"] == 1
                    await socket.send(json.dumps(["EVENT", "local", event]))
                    await socket.send(json.dumps(["OK", event["id"], True, ""]))
                else:
                    raise AssertionError(command)
        except websockets.exceptions.ConnectionClosed:
            pass

    async with serve(handler, "127.0.0.1", 0) as server:
        port_file.write_text(str(server.sockets[0].getsockname()[1]))
        await stopped.wait()


asyncio.run(main())
