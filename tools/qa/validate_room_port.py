"""Run the native port lease client against local UDP and HTTP fixtures."""
import http.server
import shutil
import socketserver
import struct
import subprocess
import tempfile
import threading
from pathlib import Path

from validate_secure_lan import CLIENT, HERE, compiler_environment


class Gateway(socketserver.BaseRequestHandler):
    events = []
    negotiation = []

    def handle(self):
        data, sock = self.request
        if data[0] == 2:
            assert len(data) == 60 and data[1] == 1 and data[36] == 17
            life, = struct.unpack_from(">I", data, 4)
            assert struct.unpack_from(">H", data, 40)[0] == 52001
            assert data[44:56] == bytes(10) + b"\xff\xff"
            if data[24] == 35:
                self.negotiation.append("legacy")
                return sock.sendto(b"\0\x81\0\1"+bytes(4), self.client_address)
            if data[24] == 36:
                self.negotiation.append("refused")
                return sock.sendto(b"\2\x81\0\2"+bytes(20), self.client_address)
            assert data[24] == 34 and data[56:60] == (bytes([8]*4) if self.events else bytes(4))
            reply = b"\2\x81\0\0" + data[4:8] + bytes(16) + data[24:42] + struct.pack(">H", 53002)
            reply += bytes(10) + b"\xff\xff" + bytes([8] * 4)
        elif data == b"\0\0":
            self.negotiation.append("address")
            return sock.sendto(b"\0\x80"+bytes(6)+bytes([8]*4), self.client_address)
        else:
            version, op, reserved, port, ext, life = struct.unpack(">BBHHHI", data)
            assert (version, op, reserved, port) == (0, 1, 0, 52001)
            assert ext == (53002 if life and len(self.events) == 4 else 52001 if life else 0)
            reply = struct.pack(">BBHIHHI", 0, 129, 0, 0, port, 53002, life)
        self.events.append((data[0], life))
        sock.sendto(reply, self.client_address)


class Igd(http.server.BaseHTTPRequestHandler):
    events = []
    records = {}

    def log_message(self, *args):
        pass

    def respond(self, fields, status=200):
        text = "".join(f"<{k}>{v}</{k}>" for k, v in fields.items())
        body = f"<root><service>{text}</service></root>".encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/normal":
            return self.respond({"URLBase": f" http://127.0.0.1:{self.server.server_port}/normal/ ",
                                 "serviceType": "urn:schemas-upnp-org:service:WANIPConnection:2",
                                 "controlURL": "\n  control \n"})
        self.respond({"serviceType": "urn:schemas-upnp-org:service:WANIPConnection:1",
                      "controlURL": self.path + "/control"})

    def do_POST(self):
        mode = self.path.split("/")[1]
        assert self.path == f"/{mode}/control"
        action = self.headers["SOAPAction"].strip('"').split("#")[1]
        body = self.rfile.read(int(self.headers["Content-Length"])).decode()
        if action == "GetExternalIPAddress":
            return self.respond({"NewExternalIPAddress": "8.8.8.8"})
        assert "<NewExternalPort>52001</NewExternalPort>" in body and "<NewProtocol>UDP</NewProtocol>" in body
        if action == "GetSpecificPortMappingEntry":
            if mode == "foreign":
                return self.respond({"NewPortMappingDescription": "other"})
            if mode not in self.records:
                return self.respond({"errorCode": 714}, 500)
            return self.respond(self.records[mode])
        self.events.append((mode, action))
        if action == "AddPortMapping":
            assert "<NewLeaseDuration>120</NewLeaseDuration>" in body
            if mode == "unsupported":
                return self.respond({"errorCode": 725}, 500)
            desc = body.split("<NewPortMappingDescription>")[1].split("<")[0]
            self.records[mode] = {"NewInternalClient": "192.168.1.2", "NewInternalPort": 52001,
                                  "NewPortMappingDescription": desc, "NewEnabled": 1,
                                  "NewLeaseDuration": 0 if mode == "permanent" else 119}
        elif action == "DeletePortMapping":
            del self.records[mode]
        else:
            raise AssertionError(action)
        self.respond({})


def run():
    with tempfile.TemporaryDirectory(prefix="nexo-port-") as folder:
        work = Path(folder)
        env = compiler_environment(work, None)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        subprocess.run([compiler, "/nologo", "/EHsc", "/std:c++20", f"/I{CLIENT}",
                        HERE / "room_port.cpp", "/link", "ws2_32.lib", "iphlpapi.lib", "winhttp.lib",
                        "xmllite.lib", "shlwapi.lib"], cwd=work, env=env, check=True)
        addr = ("127.0.0.1", 0)
        with socketserver.UDPServer(addr, Gateway) as udp, http.server.HTTPServer(addr, Igd) as httpd:
            for server in (udp, httpd):
                threading.Thread(target=server.serve_forever, daemon=True).start()
            try:
                subprocess.run([work / "room_port.exe", str(udp.server_address[1]), str(httpd.server_port)],
                               cwd=work, timeout=15, check=True)
            finally:
                udp.shutdown()
                httpd.shutdown()
        assert Gateway.events == [(v, lifetime) for v in (2, 0) for lifetime in (120, 120, 0)], Gateway.events
        assert Gateway.negotiation == ["legacy", "address", "refused"], Gateway.negotiation
        assert not Igd.records
        assert Igd.events == [("normal", "AddPortMapping"), ("normal", "AddPortMapping"),
                              ("normal", "DeletePortMapping"), ("permanent", "AddPortMapping"),
                              ("permanent", "DeletePortMapping"), ("unsupported", "AddPortMapping")], Igd.events
        print("PASS PCP, NAT-PMP and UPnP leases, renewals, cleanup, permanent and occupied port refusal")


if __name__ == "__main__":
    run()
