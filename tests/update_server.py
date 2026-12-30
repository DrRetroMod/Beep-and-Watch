#!/usr/bin/env python3
"""A stand-in for GitHub's releases on this computer, for gw-update-test. Prints its port, then every request with its headers.

Usage: update_server.py LOG"""
import hashlib, http.server, json, sys

APK = bytes(range(256)) * 4096  # 1 MB
GOOD = hashlib.sha256(APK).hexdigest()


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        with open(sys.argv[1], "a") as f:
            f.write(self.path + "\n" + "".join("  %s: %s\n" % h for h in self.headers.items()))
        base = "http://127.0.0.1:%d" % self.server.server_port
        case, _, rest = self.path.strip("/").partition("/")
        if rest.startswith("releases/download/"):
            return self.file(case)
        page = base + "/" + case + "/releases/"

        def release(tag, **asset):
            a = {"name": "BeepWatch.apk", "size": len(APK), "digest": "sha256:" + GOOD, "browser_download_url": page + "download/" + tag + "/BeepWatch.apk"}
            a.update(asset)
            return {"tag_name": tag, "draft": False, "prerelease": True, "body": "caf\u00e9 \"quoted\"\n", "assets": [{"name": "BeepWatch.ipa", "size": 5, "digest": None}, a]}

        mine = release("v0.0.2-alpha")
        if case in ("renamed301", "renamed307") and rest == "list":  # GitHub sends on to a number, for a repository that got another name
            self.send_response(int(case[-3:]))
            self.send_header("Location", base + "/" + case + "/repositories/1/releases?per_page=30")
            return self.end_headers()
        if case.startswith("renamed") and rest.startswith("repositories/"):
            page = base + "/newname/releases/"
            return self.answer(200, json.dumps([release("v0.0.3"), mine]).encode())
        old = release("v0.0.1-alpha")
        lists = {
            "newer": [old, release("v0.0.10-alpha"), release("v0.0.9-alpha"), mine],
            "older": [old], "equal": [mine, old], "empty": [],
            "final": [release("v0.0.2"), mine],
            "draft": [dict(release("v0.0.3"), draft=True), mine],
            "oddtags": [release("nightly"), release("v9"), release("v1.2.3.4"), release("v0.0.3-../../x"), mine],
            "nodigest": [release("v0.0.3", digest=None)],
            "elsewhere": [release("v0.0.3", browser_download_url="https://example.com/BeepWatch.apk")],
            "othertag": [release("v0.0.3", browser_download_url=page + "download/v0.0.1/BeepWatch.apk")],
            "wrongdigest": [release("v0.0.3", digest="sha256:" + "0" * 64)],
        }
        for k in ("cutoff", "short", "long", "moved", "moved301", "moved307", "away", "missing"):
            lists[k] = [release("v0.0.3")]
        if case in lists:
            return self.answer(200, json.dumps(lists[case]).encode())
        good = json.dumps(lists["newer"]).encode()
        if case == "malformed":
            return self.answer(200, good[: len(good) // 2])
        if case == "html":
            return self.answer(200, b"<html>Please log in to this Wi-Fi</html>")
        if case == "object":
            return self.answer(200, b'{"message": "Not Found"}')
        if case == "deep":
            return self.answer(200, b"[" * 100000)
        if case == "huge":
            return self.answer(200, b"[" + b" " * (5 << 20) + b"]")
        if case == "limited":
            return self.answer(403, b"{}")
        if case == "cutlist":
            return self.answer(200, good[:200], len(good))
        self.answer(404, b"")

    def file(self, case):
        if case in ("moved", "moved301", "moved307") and "again" not in self.path:
            self.send_response(int(case[5:] or 302))
            self.send_header("Location", self.path + "?again")
            self.end_headers()
        elif case == "away":  # to a place without https
            self.send_response(302)
            self.send_header("Location", "http://localhost:%d%s" % (self.server.server_port, self.path))
            self.end_headers()
        elif case == "missing":
            self.answer(404, b"gone")
        elif case == "cutoff":
            self.answer(200, APK[: len(APK) // 2], len(APK))
        elif case == "short":
            self.answer(200, APK[:-1])
        elif case == "long":
            self.answer(200, APK + b"x")
        else:
            self.answer(200, APK)

    def answer(self, status, body, length=None):
        self.send_response(status)
        self.send_header("Content-Length", str(len(body) if length is None else length))
        self.end_headers()
        try:
            self.wfile.write(body)
        except OSError:
            pass
        self.close_connection = True


server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
print(server.server_port, flush=True)
server.serve_forever()
