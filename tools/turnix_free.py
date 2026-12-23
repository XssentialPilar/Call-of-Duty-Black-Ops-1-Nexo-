"""One-off provisioning by the private host operator. Never linked into BO1.

Run at the operator's trusted Windows terminal with python -I -B. No daemon,
listening port, third-party dependency, command-line token or token file.
See https://turnix.io/docs/api-reference/usage and /credentials.
"""
import ctypes
import datetime as dt
import getpass
import http.client
import json
import math
import re
import ssl
import sys
import warnings

TARGET = "NEXO-BO1-TURN"
SERVICE = "turnix.io"
TTL = 12 * 3600
MAX_RESPONSE = 32768
USAGE = "/api/v1/usage/current"
ISSUE = "/api/v1/credentials/ice"
UDP = re.compile(r"turn:([a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.turnix\.io):3478\?transport=udp")


class Refused(Exception):
    """Safe operator messages only. No network response or secret values."""


def unique_fields(fields):
    result = {}
    for key, value in fields:
        if key in result:
            raise Refused("Respuesta ambigua del proveedor.")
        result[key] = value
    return result


def request(path, token):
    # Fixed origin and endpoints. Do not follow redirects, use proxies,
    # forward cookies or retry a quota refusal. Neither call includes a link.
    if path not in (USAGE, ISSUE):
        raise Refused("Ruta de servicio inválida.")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.load_default_certs(ssl.Purpose.SERVER_AUTH)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    conn = http.client.HTTPSConnection(SERVICE, timeout=8, context=context)
    try:
        headers = {"Accept": "application/json", "Authorization": "Bearer " + token}
        if path == ISSUE:
            headers["Content-Type"] = "application/json"
            body = json.dumps({"ttl": TTL}).encode("ascii")
            conn.request("POST", path, body, headers)
        else:
            conn.request("GET", path, headers=headers)
        reply = conn.getresponse()
        if reply.status == 429:
            raise Refused("El proveedor alcanzó un límite. Conserva P2P e itty.ws.")
        if reply.status != 200 or reply.headers.get_content_type() != "application/json":
            raise Refused("El proveedor no confirmó la solicitud por HTTPS.")
        raw = reply.read(MAX_RESPONSE + 1)
        if len(raw) > MAX_RESPONSE:
            raise Refused("Respuesta demasiado grande.")
        value = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_fields)
        if not isinstance(value, dict):
            raise Refused("Respuesta inesperada del proveedor.")
        return value
    finally:
        conn.close()


def free_only(info):
    # Fail closed, including for a paid subscription with overages disabled.
    plan = info.get("current_plan")
    if (not isinstance(plan, str) or plan.upper() != "FREE"
            or info.get("is_overage_available") is not False):
        raise Refused("Solo se acepta un plan Free confirmado y sin cargos por exceso.")
    used = info.get("current_period_usage_gb")
    # The current API spells this field 'avarage'.
    limit = info.get("limit_before_avarage_gb", info.get("limit_before_average_gb"))
    if (not all(type(n) in (int, float) and math.isfinite(n) for n in (used, limit))
            or not 0 <= used < limit):
        raise Refused("No hay cuota gratuita confirmada para este mes.")


def temporary(reply, token, now):
    expiry = reply.get("expiresAt")
    if not isinstance(expiry, str):
        raise Refused("Falta el vencimiento de la credencial.")
    try:
        end = dt.datetime.fromisoformat(expiry.replace("Z", "+00:00"))
    except ValueError:
        raise Refused("Vencimiento inválido.") from None
    if end.tzinfo is None or not 60 < (end - now).total_seconds() <= TTL + 300:
        raise Refused("El proveedor no devolvió un acceso temporal válido. Revisa la hora de Windows.")
    servers = reply.get("iceServers")
    if not isinstance(servers, list):
        raise Refused("Falta la lista de servidores.")
    for row in servers:
        if not isinstance(row, dict) or not isinstance(row.get("urls"), list):
            continue
        for url in row["urls"]:
            match = UDP.fullmatch(url) if isinstance(url, str) else None
            if not match:
                continue
            user, password = row.get("username"), row.get("credential")
            if (isinstance(user, str) and re.fullmatch(
                    r"[0-9a-fA-F]{8}-(?:[0-9a-fA-F]{4}-){3}[0-9a-fA-F]{12}", user)
                    and isinstance(password, str) and re.fullmatch(r"[\x21-\x7e]{1,512}", password)
                    and all(token not in v for v in (user, password, url))):
                return match.group(1) + ":3478/" + user, password, end
    raise Refused("Sin credenciales UDP compatibles de Turnix.")


def save(identity, password):
    # Windows CREDENTIALW. Persist only for this user's current logon session.
    # Its secret is the time-limited TURN password, never the management token.
    from ctypes import wintypes as w

    class Credential(ctypes.Structure):
        _fields_ = [
            ("flags", w.DWORD), ("kind", w.DWORD), ("target", w.LPWSTR),
            ("comment", w.LPWSTR), ("last_written", w.FILETIME),
            ("size", w.DWORD), ("blob", ctypes.c_void_p), ("persist", w.DWORD),
            ("count", w.DWORD), ("attributes", ctypes.c_void_p),
            ("alias", w.LPWSTR), ("name", w.LPWSTR),
        ]

    write = ctypes.WinDLL("advapi32", use_last_error=True).CredWriteW
    write.argtypes = [ctypes.POINTER(Credential), w.DWORD]
    write.restype = w.BOOL
    blob = ctypes.create_unicode_buffer(password)
    try:
        entry = Credential(kind=1, target=TARGET, size=2 * len(password),
                           blob=ctypes.addressof(blob), persist=1, name=identity)
        if not write(ctypes.byref(entry), 0):
            raise Refused("Windows no pudo guardar la credencial temporal.")
    finally:
        ctypes.memset(ctypes.addressof(blob), 0, ctypes.sizeof(blob))


def provision(token, fetch=request, store=save):
    if not re.fullmatch(r"[\x21-\x7e]{16,1024}", token):
        raise Refused("Formato de token inválido.")
    free_only(fetch(USAGE, token))
    identity, password, end = temporary(fetch(ISSUE, token), token, dt.datetime.now(dt.timezone.utc))
    store(identity, password)
    return end


def main():
    try:
        if (sys.platform != "win32" or len(sys.argv) != 1 or not sys.stdin.isatty()
                or not sys.stdout.isatty() or not sys.flags.isolated):
            raise Refused("Usa una consola privada de Windows con python -I -B y sin argumentos adicionales.")
        print("NEXO BO1 · Acceso temporal de Turnix Free para el anfitrión")
        print("Opcional. Requiere un proyecto propio Free sin facturación. Cierra la sala antes de continuar.")
        print("Solo se consulta la cuota y se solicita un acceso temporal por HTTPS a turnix.io.")
        print("Si se confirma, se reemplaza NEXO-BO1-TURN de esta cuenta de Windows.")
        print("El token de administración queda fuera del juego y de la credencial de Windows.")
        if input("Escribe FREE para continuar o pulsa Intro para cancelar. ").strip() != "FREE":
            return 0
        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            end = provision(getpass.getpass("Token privado del proyecto (oculto)  "))
        print("Acceso temporal guardado hasta", end.astimezone().strftime("%Y-%m-%d %H:%M %Z"),
              "o hasta cerrar la sesión de Windows. Crea una sala nueva en Automática.")
        return 0
    except Refused as exc:
        print(str(exc))
    except (EOFError, KeyboardInterrupt):
        print("Cancelado.")
    except Exception:
        # Suppress provider bodies, URLs, headers, stack traces and token input.
        print("No se pudo verificar el acceso. Puedes seguir con P2P e itty.ws.")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
