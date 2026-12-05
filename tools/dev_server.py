#!/usr/bin/env python3
"""Serves the web UI on a PC with made-up data - no stick needed.

    python3 tools/dev_server.py [port]        then open http://localhost:8080

The page is rebuilt from web/ on every reload. The server speaks the same
WebSocket protocol as the firmware (see RideToWooshHID/src/web/ws_messages.h)
and plays the stick: it stores key changes, "finds" Wi-Fi networks, "connects"
(the password "wrong" fails) and "installs" an update.

Test helpers (plain GET requests):
    /__scene?name=fresh|riding|update|wififail    switch the situation
    /__press?on=A_BTN,SHFT_UP_L_BTN               press buttons (empty = release)

Only Python's standard library is used.
"""
import asyncio
import base64
import copy
import hashlib
import json
import struct
import sys
from urllib.parse import parse_qs, urlparse

from embed_web import build_page

DEFAULT_MAP = {"LEFT_BTN": "LEFT", "UP_BTN": "UP", "RIGHT_BTN": "RIGHT", "DOWN_BTN": "DOWN",
               "SHFT_UP_L_BTN": "i", "SHFT_DN_L_BTN": "k", "SHFT_UP_R_BTN": "i", "SHFT_DN_R_BTN": "k"}
NETWORKS = [{"ssid": "Heimnetz", "rssi": -48, "lock": True}, {"ssid": "FRITZ!Box 7590 KL", "rssi": -63, "lock": True},
            {"ssid": "Gastzugang", "rssi": -71, "lock": False}, {"ssid": "Nachbar-WLAN-mit-langem-Namen", "rssi": -84, "lock": True}]
NOTES = ("Tasten: F1 bis F12 und Bild auf/ab lassen sich belegen.\n"
         "WLAN: Der Stick findet den Router nach einem Stromausfall schneller wieder.\n"
         "Behoben: Die Akku-Anzeige des Lenkers blieb manchmal leer.")

RIDE_ON = {"on": True, "name": "Zwift SF2", "addr": "F4:12:AB:33:9C:01", "batt": 82}
HID_ON = {"on": True, "name": "RideToWooshHID", "addr": "5E:21:9A:10:44:C7", "priv": True}
WIFI_ON = {"sta": "connected", "fail": "", "ssid": "Heimnetz", "ip": "192.168.178.57", "rssi": -52,
           "ap": False, "apSsid": "RideToWooshHID", "apClients": 0}
WIFI_NONE = {"sta": "none", "fail": "", "ssid": "", "ip": "", "rssi": 0,
             "ap": True, "apSsid": "RideToWooshHID", "apClients": 1}

SCENES = {
    "fresh": {"ride": {"on": False}, "hid": {"on": False, "name": "RideToWooshHID"}, "wifi": WIFI_NONE, "upd": {"s": "idle"}},
    "riding": {"ride": RIDE_ON, "hid": HID_ON, "wifi": WIFI_ON, "upd": {"s": "uptodate", "latest": "2.0.0"}},
    "update": {"ride": RIDE_ON, "hid": HID_ON, "wifi": WIFI_ON,
               "upd": {"s": "available", "latest": "2.1.0", "notes": NOTES}},
    "wififail": {"ride": {"on": False}, "hid": HID_ON,
                 "wifi": dict(WIFI_NONE, sta="failed", fail="auth", ssid="Heimnetz"), "upd": {"s": "idle"}},
}


class Stick:
    """The pretend stick: its state and the connected browsers."""

    def __init__(self):
        self.clients = set()
        self.pressed = []
        self.load("riding")

    def load(self, scene):
        data = copy.deepcopy(SCENES[scene])
        self.dev = {"t": "state", "fw": "2.0.0", "host": "ridetowoosh", "repo": "TheInGoF/RideToWoosh", "up": 4321, "heap": 151000,
                    "ride": data["ride"], "hid": data["hid"], "wifi": data["wifi"],
                    "cfg": {"autoUpdate": False, "hold": False, "apPassSet": False, "ota": True, "failedVersion": ""}}
        self.upd = {"t": "upd", "pct": 0, "err": "", "latest": "", "notes": "", **data["upd"]}
        self.map = dict(DEFAULT_MAP)

    async def broadcast(self, message):
        for client in list(self.clients):
            await client.send(message)

    async def push(self, *names):
        for name in names:
            await self.broadcast({"state": self.dev, "upd": self.upd, "map": {"t": "map", "map": self.map},
                                  "btn": {"t": "btn", "on": self.pressed}}[name])

    async def handle(self, m):
        kind = m.get("t")
        wifi = self.dev["wifi"]
        if kind == "setmap":
            self.map = dict(m.get("map", {}))
            await self.push("map")
        elif kind == "scan":
            await asyncio.sleep(1.2)
            await self.broadcast({"t": "scan", "nets": NETWORKS})
        elif kind == "wifi":
            wifi.update(sta="connecting", fail="", ssid=m["ssid"], ip="")
            await self.push("state")
            await asyncio.sleep(2)
            if m.get("pass") == "wrong":
                wifi.update(sta="failed", fail="auth", ap=True)
            else:
                wifi.update(sta="connected", ip="192.168.178.57", rssi=-52)
            await self.push("state")
        elif kind == "wifi_forget":
            self.dev["wifi"] = dict(WIFI_NONE)
            await self.push("state")
        elif kind == "cfg":
            for key in ("autoUpdate", "hold"):
                if key in m:
                    self.dev["cfg"][key] = m[key]
            await self.push("state")
        elif kind == "upd_check":
            self.upd.update(s="checking")
            await self.push("upd")
            await asyncio.sleep(1.5)
            self.upd.update(s="available", latest="2.1.0", notes=NOTES)
            await self.push("upd")
        elif kind == "upd_install":
            for pct in range(0, 101, 4):
                self.upd.update(s="downloading", pct=pct)
                await self.push("upd")
                await asyncio.sleep(0.15)
            self.upd.update(s="done")
            await self.push("upd")
            await asyncio.sleep(1.5)
            self.dev["fw"] = "2.1.0"
            self.upd.update(s="uptodate", pct=0)
            await self.push("state", "upd")
        elif kind == "bt_forget":
            self.dev["hid"] = {"on": False, "name": "RideToWooshHID"}
            await self.push("state")


class Client:
    """One WebSocket connection (text frames only, which is all the UI uses)."""

    def __init__(self, reader, writer):
        self.reader, self.writer = reader, writer

    async def send(self, message):
        data = json.dumps(message).encode()
        head = bytes([0x81]) + (bytes([len(data)]) if len(data) < 126 else bytes([126]) + struct.pack(">H", len(data)))
        try:
            self.writer.write(head + data)
            await self.writer.drain()
        except ConnectionError:
            pass

    async def receive(self):
        """Returns the next text message, or None when the browser left."""
        while True:
            head = await self.reader.readexactly(2)
            opcode, length = head[0] & 0x0F, head[1] & 0x7F
            if length == 126:
                length = struct.unpack(">H", await self.reader.readexactly(2))[0]
            elif length == 127:
                length = struct.unpack(">Q", await self.reader.readexactly(8))[0]
            mask = await self.reader.readexactly(4)
            data = bytes(b ^ mask[i % 4] for i, b in enumerate(await self.reader.readexactly(length)))
            if opcode == 8:
                return None
            if opcode == 1:
                return json.loads(data)


stick = Stick()


async def websocket(reader, writer, key):
    accept = base64.b64encode(hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
    writer.write(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                  f"Sec-WebSocket-Accept: {accept}\r\n\r\n").encode())
    client = Client(reader, writer)
    stick.clients.add(client)
    try:
        for message in (stick.dev, {"t": "map", "map": stick.map}, stick.upd, {"t": "btn", "on": stick.pressed}):
            await client.send(message)
        while (message := await client.receive()) is not None:
            asyncio.ensure_future(stick.handle(message))
    except (asyncio.IncompleteReadError, ConnectionError):
        pass
    finally:
        stick.clients.discard(client)


async def http(writer, url):
    query = parse_qs(url.query)
    status, kind, body = "200 OK", "text/plain", b"ok"
    if url.path == "/":
        kind, body = "text/html; charset=utf-8", build_page().encode()
    elif url.path == "/status":
        kind, body = "application/json", json.dumps(stick.dev).encode()
    elif url.path == "/__scene" and query.get("name", [""])[0] in SCENES:
        stick.load(query["name"][0])
        stick.pressed = []
        await stick.push("state", "upd", "map", "btn")
    elif url.path == "/__press":
        stick.pressed = [b for b in query.get("on", [""])[0].split(",") if b]
        await stick.push("btn")
    else:
        status, body = "404 Not Found", b"not found"
    writer.write(f"HTTP/1.1 {status}\r\nContent-Type: {kind}\r\nContent-Length: {len(body)}\r\n"
                 "Cache-Control: no-store\r\nConnection: close\r\n\r\n".encode() + body)
    await writer.drain()


async def serve(reader, writer):
    try:
        request = (await reader.readuntil(b"\r\n\r\n")).decode(errors="replace").split("\r\n")
        target = request[0].split(" ")[1]
        headers = {k.lower(): v for k, v in (line.split(": ", 1) for line in request[1:] if ": " in line)}
        if "sec-websocket-key" in headers:
            await websocket(reader, writer, headers["sec-websocket-key"])
        else:
            await http(writer, urlparse(target))
    except (asyncio.IncompleteReadError, ConnectionError, IndexError):
        pass
    finally:
        writer.close()


async def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
    server = await asyncio.start_server(serve, "127.0.0.1", port)
    print(f"RideToWoosh web UI with test data: http://localhost:{port}")
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    asyncio.run(main())
