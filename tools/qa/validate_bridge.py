"""Address-free invitation and optional UDP upgrade. Offline by default.

Only a standalone filtered fixture can select the loopback WebSocket endpoint.
The optional --live path uses two test clients and no saved player data.
"""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re
import socket
import socketserver
import struct
import subprocess
import tempfile
import threading
import time

from validate_secure_lan import compiler_environment, compile_fixture, direct
from validate_filtered_ice import Gateways


def frame(body, opcode=1):
    n = len(body)
    length = bytes([n]) if n < 126 else b"\x7e" + struct.pack("!H", n) if n <= 65535 else b"\x7f" + struct.pack("!Q", n)
    return bytes([128 | opcode]) + length + body


class Socket(socketserver.StreamRequestHandler):
    def handle(self):
        self.write_lock = threading.Lock()
        self.sent = []
        self.uid = None
        try:
            self.request.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            self.request.settimeout(40)
            first = self.rfile.readline(200)
            if not re.fullmatch(rb"GET /c/nx6[a-f0-9]{32} HTTP/1.1\r\n", first):
                raise ValueError("wrong endpoint")
            headers = {}
            for _ in range(40):
                line = self.rfile.readline(4096)
                if line == b"\r\n":
                    break
                k, v = line.decode("ascii").split(":", 1)
                headers[k.lower()] = v.strip()
            assert not ({"cookie", "authorization"} & headers.keys())
            with self.server.lock:
                self.server.attempts += 1
            if self.server.reject:
                # The client must never follow an alternate path. A policy
                # refusal must end retries on this socket, without losing ICE.
                self.wfile.write(self.server.reject + b"Connection: close\r\nContent-Length: 0\r\n\r\n")
                return
            key = headers["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
            accept = base64.b64encode(hashlib.sha1(key.encode()).digest())
            self.wfile.write(b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                             b"Connection: Upgrade\r\nSec-WebSocket-Accept: " + accept + b"\r\n\r\n")
            with self.server.lock:
                self.server.total += 1
                self.uid = f"u{self.server.total:05d}"
                self.channel = first
                self.server.clients[self.uid] = self
            # A notice and an unauthenticated envelope must not admit anyone.
            self.emit(b'{"type":"join","self":true,"uid":"fake"}')
            for tag in (b'NX4.', b'NX5.', b'NX6.'):
                self.emit(b'{"uid":"fake","message":"' + tag + b'A' * 128 + b'"}')
            while True:
                prefix = self.rfile.read(2)
                if len(prefix) < 2:
                    break
                opcode = prefix[0] & 15
                assert prefix[1] & 128
                n = prefix[1] & 127
                if n >= 126:
                    n = struct.unpack("!H" if n == 126 else "!Q", self.rfile.read(2 if n == 126 else 8))[0]
                assert n <= 70000
                mask = self.rfile.read(4)
                body = self.rfile.read(n)
                if len(body) < n:
                    break
                body = bytes(x ^ mask[i % 4] for i, x in enumerate(body))
                if opcode == 8:
                    self.emit(body, 8)
                    break
                if opcode == 9:
                    self.emit(body, 10)
                    continue
                assert opcode == 1
                self.dispatch(body)
        except (ConnectionError, TimeoutError, OSError):
            pass
        except Exception as error:
            self.server.errors.append(type(error).__name__)
        finally:
            with self.server.lock:
                self.server.clients.pop(self.uid, None)

    def emit(self, body, opcode=1):
        with self.write_lock:
            self.wfile.write(frame(body, opcode))

    def dispatch(self, body):
        recipient = None
        if body.startswith(b"\x1f"):
            _, recipient, body = body.split(b"\x1f", 2)
            recipient = recipient.decode("ascii")
        text = json.loads(body)
        assert text.startswith("NX6.")
        raw = base64.b64decode(text[4:], validate=True)
        assert len(raw) <= 49152 and b"nexo://" not in raw and b"nexo-bo1-" not in raw
        assert b"Z" * 48 not in raw and b"A" * 48 not in raw
        now = time.monotonic()
        self.sent = [t for t in self.sent if now - t < 10] + [now]
        assert len(self.sent) < 500
        data = json.dumps({"uid": self.uid, "date": 0, "message": text}, separators=(",", ":")).encode()
        with self.server.lock:
            destinations = [c for c in self.server.clients.values()
                            if self.channel == c.channel and self is not c and recipient in (None, c.uid)]
            self.server.messages += 1
            self.server.peak = max(self.server.peak, len(self.sent))
            if self.server.interrupt and len(raw) > 1200:
                self.server.large += 1
                if self.server.large == 35:
                    for player in self.server.clients.values():
                        player.request.shutdown(socket.SHUT_RDWR)
                    return
        for other in destinations:
            try:
                if self.server.tamper and len(raw) > 500:
                    changed = bytearray(raw)
                    changed[-1] ^= 1
                    other.emit(data.replace(text[4:].encode(), base64.b64encode(changed)))
                    other.emit(data)
                other.emit(data)
            except OSError:
                pass


class Relay(socketserver.ThreadingTCPServer):
    daemon_threads = True

    def __init__(self, tamper=False, interrupt=False, reject=None):
        super().__init__(("127.0.0.1", 0), Socket)
        self.lock = threading.Lock()
        self.clients, self.errors = {}, []
        self.messages = self.peak = self.total = 0
        self.reject, self.attempts = reject, 0
        self.tamper = tamper
        self.interrupt, self.large = interrupt, 0

    def __enter__(self):
        self.worker = threading.Thread(target=self.serve_forever, daemon=True)
        self.worker.start()
        return self

    def __exit__(self, *args):
        self.shutdown()
        self.worker.join()
        self.server_close()
        if self.errors:
            raise RuntimeError(self.errors)


class Assisted(Gateways):
    """Forward authenticated clients' secondary ICE paths on loopback only."""
    def __init__(self, lose=False, policy="preferred"):
        super().__init__(0)
        self.lose, self.policy = lose, policy
        self.guests = 0
        self.route_label = {
            "preferred": "encrypted bridge then UDP",
            "mixed": "one UDP and one private guest",
        }.get(policy, "bridge only")

    def one_link(self, role):
        if role == "guest":
            self.guests += 1
        if self.policy == "mixed":
            if role == "host":
                return {"NEXO_TEST_MIXED": "1"}
            return {"NEXO_TEST_DIRECT" if self.guests == 1 else "NEXO_TEST_OPTOUT": "1"}
        if self.policy == "private-" + role:
            return {"NEXO_TEST_OPTOUT": "1"}
        return {}

    def discard(self, src):
        # Exercise loss only after both directions carried real game frames.
        return self.lose and min(self.sent) >= 96


def upgrade(binary, env, mode, lose):
    with Relay() as relay, Assisted(lose) as gateway:
        local = dict(env, NEXO_TEST_BRIDGE="offline", NEXO_TEST_UPGRADE="1",
                     NEXO_TEST_BRIDGE_PORT=str(relay.server_address[1]))
        if lose:
            local["NEXO_TEST_LOST"] = "1"
        result = direct(binary, local, "ice-shared-long-stun", gateway=gateway)
        assert min(gateway.sent) >= 48 and relay.total == 2 and relay.messages
        if lose:
            assert gateway.dropped and min(gateway.sent) >= 96
        print(f"PASS {mode} verified UDP upgrade, mapping loss={lose}, forwarded={gateway.sent}, "
              f"accepted [initial, UDP, web] {result['guests'][0]['observed']}", flush=True)


def check_direct(binary, env, mode, policy):
    rejected = {
        "limited": b"HTTP/1.1 429 Too Many Requests\r\nRetry-After: 60\r\n",
        "redirect": b"HTTP/1.1 307 Temporary Redirect\r\nLocation: /unexpected\r\n",
    }
    with Relay(reject=rejected.get(policy)) as relay, Assisted(policy=policy) as gateway, socket.socket() as unavailable:
        unavailable.bind(("127.0.0.1", 0))
        port = unavailable.getsockname()[1] if policy == "offline" else relay.server_address[1]
        local = dict(env, NEXO_TEST_BRIDGE="offline", NEXO_TEST_BRIDGE_PORT=str(port))
        if policy in rejected or policy == "offline":
            # No authenticated bootstrap means no invitation and no fallback
            # to an older URL containing the host's network coordinates.
            subprocess.run([str(binary), "bridge-unavailable"], env=local, check=True, timeout=10)
            assert not relay.total and not relay.messages and not any(gateway.sent)
            assert relay.attempts == int(policy in rejected)
        else:
            if policy == "preferred":
                local["NEXO_TEST_DIRECT"] = "1"
            direct(binary, local, "ice-shared-long-stun", gateway=gateway)
            assert relay.total == 2 and relay.messages
            if policy == "preferred":
                assert min(gateway.sent) >= 48
            else:
                assert not any(gateway.endpoints) and not gateway.dropped
        print(f"PASS {mode} policy={policy}, bridge sockets={relay.total}, forwarded={gateway.sent}", flush=True)


def mixed(binary, env, mode):
    """One URL. The second guest independently selects bridge-only delivery."""
    with Relay() as relay, Assisted(policy="mixed") as gateway:
        local = dict(env, NEXO_TEST_BRIDGE="offline", NEXO_TEST_BRIDGE_PORT=str(relay.server_address[1]))
        result = direct(binary, local, "ice-shared-long-stun", 2, gateway=gateway)
        assert relay.total == 3 and gateway.guests == 2 and min(gateway.sent) >= 48
        accepted = [client["observed"] for client in result["guests"]]
        assert accepted[0][1] >= 24 and accepted[1] == [0, 0, 48]
        print(f"PASS {mode} mixed routes, accepted [initial, UDP, web] {accepted}", flush=True)


def run(binary, env, mode, relay=None, count=1):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as silent:
        silent.bind(("127.0.0.1", 0))
        local = dict(env, NEXO_TEST_BRIDGE="offline" if relay else "live",
                     NEXO_TEST_OPTOUT="1",
                     NEXO_TEST_LOOPBACK_PORT=str(silent.getsockname()[1]))
        for key in ["NEXO_TEST_MAPPED", "NEXO_TEST_LEASE_PORT", "NEXO_TEST_DISCOVERY_PORT",
                    "NEXO_TEST_BRIDGE_PORT"]:
            local.pop(key, None)
        if relay:
            local["NEXO_TEST_BRIDGE_PORT"] = str(relay.server_address[1])
            if relay.interrupt:
                local["NEXO_TEST_RECONNECT"] = "1"
        result = direct(binary, local, "ice-shared-long-stun", count)
        print(f"{mode} first to last verified echo: {result['guests'][0]['echo_span_ms']} ms", flush=True)
        # Private users must not even create an ICE agent. The executable
        # checks that directly, and the UDP gateway sees no connectivity probes.
        silent.setblocking(False)
        try:
            silent.recvfrom(65535)
        except BlockingIOError:
            pass
        else:
            raise AssertionError("unexpected UDP datagram in private mode")
        if relay:
            assert relay.messages and relay.total >= count + 1
            if relay.interrupt:
                assert relay.large >= 35 and relay.total >= 4
                print("PASS simultaneous WebSocket reconnection after link rotation", flush=True)
            print(f"Mock WebSocket clients={relay.total}, frames={relay.messages}, peak per 10s={relay.peak}", flush=True)
        print(f"PASS {mode} one paste, no UDP delivery, authenticated bridge for {count} guest(s)", flush=True)
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--live", action="store_true", help="Use the real itty.ws service, one synthetic guest")
    parser.add_argument("--full", action="store_true", help="Offline full lobby test")
    parser.add_argument("--soak", action="store_true", help="Offline active guest past link expiry and the idle threshold")
    parser.add_argument("--interrupt", action="store_true", help="Offline reconnect both PCs after changing the link")
    parser.add_argument("--upgrade", action="store_true", help="Offline UDP upgrade and loss of a working mapping")
    parser.add_argument("--direct", action="store_true", help="UDP priority, failed bootstrap and privacy on either peer")
    parser.add_argument("--mixed", action="store_true", help="One direct guest and one relayed guest in the same room")
    parser.add_argument("--mode", choices=["MP", "SP"])
    parser.add_argument("--reuse", type=Path, help="Directory of previously compiled standalone test fixtures")
    args = parser.parse_args()
    if sum((args.live, args.full, args.interrupt, args.upgrade, args.direct, args.mixed, args.soak)) > 1:
        parser.error("Select only one scenario per invocation")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        base = {k: v for k, v in compiler_environment(work, None).items() if not k.startswith("NEXO_TEST")}
        for mode in ([args.mode] if args.mode else ["MP", "SP"]):
            env = dict(base, BO1_N4_QA="1", NEXO_QA_LAN=mode)
            binary = (args.reuse.resolve() / f"secure-{mode}.exe" if args.reuse else
                      compile_fixture(work, args.sdk.resolve(), env, mode, filtered=True))
            subprocess.run([str(binary), "bridge-packets"], env=env, check=True, timeout=15)
            # Only after checking the production candidate rules, restrict
            # auxiliary test ICE to 127.0.0.1. No TURN account is configured.
            env.update(NEXO_TEST_UDP_PAIR="1", NEXO_TEST_TURN="bridge")
            if args.soak:
                env["NEXO_TEST_SOAK"] = "1"
            if args.live:
                run(binary, env, mode)
            elif args.mixed:
                mixed(binary, env, mode)
            elif args.direct:
                for policy in ("preferred", "private-guest", "private-host", "offline", "limited", "redirect"):
                    check_direct(binary, env, mode, policy)
            elif args.upgrade:
                for lose in (False, True):
                    upgrade(binary, env, mode, lose)
            else:
                with Relay(tamper=not args.full, interrupt=args.interrupt) as relay:
                    run(binary, env, mode, relay, (17 if mode == "MP" else 3) if args.full else 1)


if __name__ == "__main__":
    main()
