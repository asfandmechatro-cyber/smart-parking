"""Pretend ESP32 for testing the website without the hardware.

Run:   python tools/mock_board.py
Open:  http://127.0.0.1:8765   (the page connects to this address automatically)

It answers the same requests as the firmware: /status, /reserve?slot=n, /open, /close.
To fake a car in a bay, open  http://127.0.0.1:8765/sim?slot=2  (again to remove it).
"""
import http.server
import json
import pathlib
from urllib.parse import urlparse, parse_qs

PAGE = pathlib.Path(__file__).resolve().parent.parent / "website" / "index.html"
SLOTS = 4
state = {"slots": [0] * SLOTS, "reserved": [0] * SLOTS, "gate": "CLOSED"}


class Board(http.server.BaseHTTPRequestHandler):
    def send(self, code, body, kind="application/json"):
        data = body if isinstance(body, bytes) else body.encode()
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(data)

    def status(self):
        self.send(200, json.dumps(state))

    def slot(self, query):
        try:
            i = int(query.get("slot", ["0"])[0]) - 1
        except ValueError:
            i = -1
        return i if 0 <= i < SLOTS else None

    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/status":
            self.status()
        elif url.path == "/sim":
            i = self.slot(parse_qs(url.query))
            if i is None:
                return self.send(400, "bad slot", "text/plain")
            state["slots"][i] ^= 1
            if not state["slots"][i]:
                state["reserved"][i] = 0  # the car left: reservation used up, like the firmware
            self.status()
        else:
            self.send(200, PAGE.read_bytes(), "text/html")

    def do_POST(self):
        url = urlparse(self.path)
        print("POST", self.path, flush=True)
        if url.path == "/reserve":
            i = self.slot(parse_qs(url.query))
            if i is None:
                return self.send(400, "bad slot", "text/plain")
            if state["slots"][i] or state["reserved"][i]:
                return self.send(409, "slot not free", "text/plain")
            state["reserved"][i] = 1
        elif url.path == "/open":
            state["gate"] = "OPEN"
        elif url.path == "/close":
            state["gate"] = "CLOSED"
        else:
            return self.send(404, "not found", "text/plain")
        self.status()

    def do_OPTIONS(self):
        self.send_response(204)
        for k, v in (("Access-Control-Allow-Origin", "*"), ("Access-Control-Allow-Methods", "GET, POST, OPTIONS"),
                     ("Access-Control-Allow-Headers", "*"), ("Access-Control-Allow-Private-Network", "true")):
            self.send_header(k, v)
        self.end_headers()


if __name__ == "__main__":
    print("Mock board on http://127.0.0.1:8765  (Ctrl+C to stop)")
    http.server.ThreadingHTTPServer(("127.0.0.1", 8765), Board).serve_forever()
