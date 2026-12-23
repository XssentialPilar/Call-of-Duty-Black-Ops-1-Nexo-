"""Offline operator-tool checks. Never contact a real server or the Windows vault."""
import ctypes
import datetime as dt
import importlib.util
import json
from email.message import Message
from pathlib import Path
import ssl
import sys
from unittest.mock import patch

source = Path(__file__).resolve().parents[1] / "turnix_free.py"
spec = importlib.util.spec_from_file_location("test_issuer", source)
issuer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(issuer)
token = "test-token-only-for-local-response-checks"
user = "12345678-abcd-1234-0000-123456789abc"
password = "temporary-synthetic-login"
login = "test-region.turnix.io:3478/" + user
expiry = dt.datetime.now(dt.timezone.utc) + dt.timedelta(hours=2)
free = {"current_plan": "FREE", "current_period_usage_gb": 2.5,
        "is_overage_available": False, "limit_before_avarage_gb": 10}


def credentials(url="turn:test-region.turnix.io:3478?transport=udp", secret=password, name=user, end=expiry):
    return {"iceServers": [{"urls": ["stun:stun.turnix.io:3478"]},
                            {"urls": [url], "credential": secret, "username": name}],
            "expiresAt": end.isoformat()}


def exercise(responses, accept, calls):
    got, saved = [], []

    class Connection:
        def __init__(self, host, timeout, context):
            assert host == "turnix.io" and timeout < 12
            assert context.verify_mode == ssl.CERT_REQUIRED and context.check_hostname
            assert context.minimum_version >= ssl.TLSVersion.TLSv1_2
            self.headers = Message()
            self.headers["Content-Type"] = "application/json"

        def request(self, method, path, body=None, headers=None):
            assert headers["Authorization"] == "Bearer " + token
            assert token not in path
            got.append(path)
            if len(got) == 1:
                assert method == "GET" and body is None
            else:
                assert method == "POST" and json.loads(body) == {"ttl": 43200}

        def getresponse(self):
            self.status, self.data = responses[len(got) - 1]
            return self

        def read(self, max_size):
            assert max_size == issuer.MAX_RESPONSE + 1
            return self.data if isinstance(self.data, bytes) else json.dumps(self.data).encode()

        def close(self):
            pass

    with patch.object(issuer.http.client, "HTTPSConnection", Connection):
        try:
            assert issuer.provision(token, store=lambda *t: saved.append(t)) == expiry
            assert accept
        except issuer.Refused as error:
            assert not accept and token not in str(error) and password not in str(error)
    assert saved == ([(login, password)] if accept else [])
    assert got == [issuer.USAGE, issuer.ISSUE][:calls]


def vault_layout():
    # Check the exact CREDENTIALW passed to the OS without calling CredWrite.
    if sys.platform != "win32":
        return
    checked = []

    class Write:
        def __call__(self, pointer, flags):
            row = pointer._obj
            assert ctypes.sizeof(row) == (80 if ctypes.sizeof(ctypes.c_void_p) == 8 else 52)
            assert (row.kind, row.persist, row.name, flags) == (1, 1, login, 0)
            assert row.target == "NEXO-BO1-TURN" and row.size == 2 * len(password)
            assert ctypes.string_at(row.blob, row.size).decode("utf-16le") == password
            checked.append(True)
            return True

    class Vault:
        CredWriteW = Write()

    with patch.object(ctypes, "WinDLL", return_value=Vault()):
        issuer.save(login, password)
    assert checked == [True]


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Enable assertions")
    for settings in ({"current_plan": "STARTUP"}, {"current_plan": None},
                     {"is_overage_available": True}, {"is_overage_available": 0},
                     {"current_period_usage_gb": 10}, {"current_period_usage_gb": -1},
                     {"limit_before_avarage_gb": None}, {"current_period_usage_gb": "1"}):
        exercise([(200, dict(free, **settings))], False, 1)
    for result in [(429, {}), (307, {}), (401, {}), (200, {}),
                   (200, b'{"current_plan":"FREE","current_plan":"PAID"}'),
                   (200, b' ' * (issuer.MAX_RESPONSE + 1))]:
        exercise([result], False, 1)
    for result in [(429, {}), (302, {}), (200, {}), (200, credentials(secret=token)),
                   (200, credentials(name="bad")), (200, credentials(secret="a\nb")),
                   (200, credentials(end=expiry + dt.timedelta(days=7))),
                   (200, credentials(end=expiry - dt.timedelta(hours=4))),
                   (200, credentials("turn:turnix.io.example.org:3478?transport=udp")),
                   (200, credentials("turn:localhost:3478?transport=udp")),
                   (200, credentials("turn:test.turnix.io:3478?transport=tcp"))]:
        exercise([(200, free), result], False, 2)
    exercise([(200, free), (200, credentials())], True, 2)
    vault_layout()
    print("PASS free only, quota, HTTPS policy, redirects, expiry, TURN/UDP origin, 25 refusals and simulated session storage")
