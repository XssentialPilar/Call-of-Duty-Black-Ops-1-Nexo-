"""Loopback UDP gateways with stable mappings and restricted inbound traffic.

Exercise only the retired local test URL with a router lease or an address lookup, then
the optional reverse mode with two restricted peers. All sockets use loopback.
"""
import argparse
import queue
import select
import socket
import struct
import subprocess
import tempfile
import threading
import time
from pathlib import Path

from validate_secure_lan import compiler_environment, compile_fixture, direct


class Gateways:
    def __init__(self, paste_delay=2):
        self.paste_delay = paste_delay
        self.endpoints = [None, None]
        self.sent = [0, 0]
        self.dropped = 0
        self.stop = threading.Event()
        self.guest_started = threading.Event()
        self.sockets = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(2)]
        for sock in self.sockets:
            sock.bind(("127.0.0.1", 0))
        self.worker = threading.Thread(target=self.run)

    def port(self, role):
        return self.sockets[0 if role == "guest" else 1].getsockname()[1]

    def wait_for_guest(self):
        if not self.guest_started.wait(5):
            raise RuntimeError("Guest failed to send a simultaneous check")
        # Hold back the guest link, like a human copying it to the host.
        time.sleep(self.paste_delay)

    def discard(self, src):
        return False

    def run(self):
        while not self.stop.is_set():
            for incoming in select.select(self.sockets, [], [], .05)[0]:
                dst = self.sockets.index(incoming)
                src = 1 - dst
                try:
                    packet, sender = incoming.recvfrom(65535)
                except ConnectionResetError:
                    continue
                if sender[0] != "127.0.0.1" or sender[1] < 1024:
                    continue
                self.endpoints[src] = sender
                if not self.endpoints[dst] or self.discard(src):
                    self.dropped += 1
                    if src == 1:
                        self.guest_started.set()
                    continue
                self.sockets[src].sendto(packet, self.endpoints[dst])
                self.sent[src] += 1

    def __enter__(self):
        self.worker.start()
        return self

    def __exit__(self, *_):
        self.stop.set()
        self.worker.join()
        for sock in self.sockets:
            sock.close()


class SingleLink(Gateways):
    """A guest pastes only the host URL. No guest address is signaled back."""
    def __init__(self, lease):
        super().__init__()
        self.lease = lease
        self.lookups = 0
        if not lease:
            self.discovery = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            self.discovery.bind(("127.0.0.1", 0))
            self.discovery.settimeout(.1)
            self.server = threading.Thread(target=self.lookup)

    def one_link(self, role):
        env = {"NEXO_TEST_MAPPED": "1"}
        if role == "host":
            if self.lease:
                env["NEXO_TEST_LEASE_PORT"] = str(self.port("guest"))
            else:
                env["NEXO_TEST_DISCOVERY_PORT"] = str(self.discovery.getsockname()[1])
        return env

    def register_host(self, host):
        if self.lease:
            lines = queue.Queue()
            threading.Thread(target=lambda: lines.put(host.stdout.readline()), daemon=True).start()
            line = lines.get(timeout=10)
            if not line.startswith("LISTENER ") or not 1024 <= int(line.split()[1]) <= 65535:
                raise RuntimeError("Missing local listener for router lease")
            self.endpoints[0] = ("127.0.0.1", int(line.split()[1]))

    def lookup(self):
        while not self.stop.is_set():
            try:
                packet, sender = self.discovery.recvfrom(2048)
            except (socket.timeout, ConnectionResetError):
                continue
            if sender[0] != "127.0.0.1" or len(packet)<20 or packet[:2] != b"\0\1" or packet[4:8] != b"\x21\x12\xa4\x42":
                continue
            self.endpoints[self.lookup_side()] = sender
            self.lookups += 1
            # Synthetic XOR-MAPPED-ADDRESS. The C++ shim requires the encoded
            # public port to match and replaces the address with 127.0.0.1.
            mapped = self.port("host" if self.lookup_side() else "guest")
            value = struct.pack("!HHHHI", 32, 8, 1, mapped ^ 0x2112, 0x08080808 ^ 0x2112A442)
            self.discovery.sendto(b"\x01\x01\0\x0c" + packet[4:20] + value, sender)

    def lookup_side(self):
        return 0

    def discard(self, src):
        # Lose the first datagram, as on a recently created UDP path.
        return src == 1 and not self.dropped

    def wait_for_guest(self):
        raise AssertionError("A one-link join must not ask for a return URL")

    def __enter__(self):
        if not self.lease:
            self.server.start()
        return super().__enter__()

    def __exit__(self, *args):
        super().__exit__(*args)
        if not self.lease:
            self.server.join()
            self.discovery.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--blocked", action="store_true", help="Also verify the full two-minute no-response window")
    parser.add_argument("--late-paste", action="store_true", help="Deliver the Zombies guest link after 34 seconds, past the first ICE check")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        env = compiler_environment(work, None)
        for mode in ("MP", "SP"):
            env.update(BO1_N4_QA="1", NEXO_QA_LAN=mode)
            binary = compile_fixture(work, args.sdk.resolve(), env, mode, filtered=True, legacy_local=True)
            for lease in (True, False):
                kind = "ice-shared-gaps-long" + ("" if lease else "-stun")
                with SingleLink(lease) as gateways:
                    direct(binary, env, kind, gateway=gateways)
                if not gateways.dropped or min(gateways.sent)<48 or bool(gateways.lookups)==lease:
                    raise RuntimeError("One-link route not verified")
                print(f"PASS {mode} single room URL, router lease={lease}, local STUN queries={gateways.lookups}", flush=True)
            with Gateways(34 if args.late_paste and mode == "SP" else 2) as gateways:
                direct(binary, env, "ice-shared-reverse-gaps-long", gateway=gateways)
            if not gateways.dropped or min(gateways.sent) < 48:
                raise RuntimeError("Test failed to traverse both gateways")
            print(f"PASS {mode} restricted ingress, dropped={gateways.dropped}, relayed locally={gateways.sent}")
            if mode == "MP" and args.blocked:
                with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as silent:
                    silent.bind(("127.0.0.1", 0))
                    local = dict(env, NEXO_TEST_LOOPBACK_PORT=str(silent.getsockname()[1]))
                    subprocess.run([binary, "blocked"], cwd=work, env=local, check=True, timeout=140)
                    silent.settimeout(1)
                    assert silent.recvfrom(65535)[1][0] == "127.0.0.1"


if __name__ == "__main__":
    main()
