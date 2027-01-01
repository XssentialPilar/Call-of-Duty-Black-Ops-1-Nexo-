"""Build the standalone Win32 LAN transport fixture and exercise local sockets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import tempfile
import threading
import queue

HERE = Path(__file__).resolve().parent
CLIENT = HERE.parents[1] / "engine/overlay/src/client"
LIBS = ("wolfssl", "mbedtls", "tfpsacrypto")


def compiler_environment(work, vcvars):
    if not vcvars:
        vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
        install = sp.check_output(
            [vswhere, "-latest", "-products", "*", "-requires",
             "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
            text=True,
        ).strip()
        vcvars = Path(install) / "VC/Auxiliary/Build/vcvarsall.bat"
    if not vcvars.is_file():
        raise SystemExit("Supply --vcvars with the path to vcvarsall.bat.")
    script = work / "environment.cmd"
    script.write_text('@echo off\ncall "%NX_QA_VCVARS%" x86 >nul || exit /b 1\nset\n', encoding="ascii")
    output = sp.check_output(
        ["cmd.exe", "/d", "/u", "/c", script.name], cwd=work,
        env={**os.environ, "NX_QA_VCVARS": str(vcvars.resolve())},
    ).decode("utf-16le")
    return {k: v for line in output.splitlines() if "=" in line and not line.startswith("=")
            for k, v in [line.split("=", 1)]}


def compile_fixture(work, sdk, env, mode, *, filtered=False, fixture_ice=None, legacy_local=False):
    vectors = []
    for length in (1, 64, 65, 1024 * 1024):
        key = hashlib.pbkdf2_hmac("sha256", b"A" * length, bytes(range(16)), 600000, 32)
        vectors.append(f"reference({length}, {{" + ",".join(map(str, key)) + "});")
    (work / "pbkdf2_vectors.h").write_text("\n".join(vectors) + "\n", encoding="ascii")
    binary = work / f"secure-{mode}.exe"
    search_path = next(value for name, value in env.items() if name.upper() == "PATH")
    compiler = shutil.which("cl.exe", path=search_path)
    if not compiler:
        raise SystemExit("Win32 C++ compiler not available.")
    sp.run([
        compiler, "/nologo", "/MD", "/O2", "/EHsc", "/std:c++20",
        *(["/DNEXO_LOCAL_ROUTE_FIXTURE"] if legacy_local else []),
        *(["/DNEXO_FILTER_TEST"] if filtered else []),
        "/D_CRT_SECURE_NO_WARNINGS", "/DBO1_LOCAL_MODULES", "/DNEXO_TEST_KEY", f"/DKISAK_{mode}",
        f"/I{work}", f"/I{CLIENT}", f"/I{sdk / 'include'}",
        f"/I{sdk.parents[1] / 'ice/install/include'}", HERE / "filtered_ice.cpp" if filtered else CLIENT / "bo1_p2p.cpp",
        HERE / "secure_lan.cpp", CLIENT / "bo1_lan.cpp", CLIENT / "bo1_dtls.cpp",
        f"/Fe:{binary}", "/link", *(sdk / "lib" / f"{name}.lib" for name in LIBS),
        fixture_ice or sdk.parents[1] / "ice/install/lib/juice.lib", "user32.lib",
        "bcrypt.lib", "iphlpapi.lib", "ws2_32.lib", "advapi32.lib", "crypt32.lib",
    ], cwd=work, env=env, check=True)
    sp.run([binary], cwd=work, env=env, check=True, timeout=30)
    return binary


def start(binary, env, role, kind, arg):
    return sp.Popen([binary, role, kind, arg], cwd=binary.parent, env=env,
                    stdout=sp.PIPE, stderr=sp.STDOUT, text=True)


def session(binary, env, kind, count):
    host = start(binary, env, "host", kind, str(count))
    clients = []
    try:
        line = queue.Queue()
        threading.Thread(target=lambda: line.put(host.stdout.readline()), daemon=True).start()
        try:
            ready = line.get(timeout=10).strip()
        except queue.Empty:
            raise RuntimeError("Host did not bind its local socket.") from None
        match = re.fullmatch(r"BOUND ([0-9.]+:[0-9]+)", ready)
        if not match:
            raise RuntimeError(f"Host failed to bind: {ready}")
        for _ in range(count):
            clients.append(start(binary, env, "guest", kind, match.group(1)))
        report = []
        errors = []
        for proc in [host, *clients]:
            text = proc.communicate(timeout=30)[0]
            if proc.returncode:
                errors.append(f"{proc.args[1]} exited with {proc.returncode}: {text}")
            else:
                report.append(json.loads(text))
        if errors:
            raise RuntimeError(" | ".join(errors))
        return {"password": kind, "host": report[0], "guests": report[1:]}
    finally:
        for proc in [host, *clients]:
            if proc.poll() is None:
                proc.terminate()
            proc.wait(timeout=5)


def direct(binary, env, kind, count=1, *, gateway=None):
    # Private pipes carry synthetic test invitations. Never use the desktop clipboard.
    processes = []

    def launch(role, number):
        local = env if not gateway else dict(env, NEXO_TEST_LOOPBACK_PORT=str(gateway.port(role)))
        if gateway and hasattr(gateway, "one_link"):
            local.update(gateway.one_link(role))
        proc = sp.Popen([binary, role, kind, str(number)], cwd=binary.parent, env=local,
                        stdin=sp.PIPE, stdout=sp.PIPE, text=True)
        processes.append(proc)
        return proc

    def read_code(sender, shared=False):
        lines = queue.Queue()
        threading.Thread(target=lambda: lines.put(sender.stdout.readline()), daemon=True).start()
        code = lines.get(timeout=35)
        action = "room" if shared else "guest" if "reverse" in kind else "(?:pass|join|retry|accept)"
        if not re.fullmatch(r"nexo-bo1-1\.4\.2-s2://(?:zm|mp)/" + action + r"/[A-Za-z0-9_-]{30,930}#[A-Za-z0-9_-]{43}\n", code):
            raise RuntimeError("Failed to exchange ICE descriptions")
        return code

    def forward(sender, receiver):
        invitation = read_code(sender)
        if gateway:
            gateway.wait_for_guest()
        receiver.stdin.write(invitation)
        receiver.stdin.flush()

    try:
        host = launch("host", count)
        if gateway and hasattr(gateway, "register_host"):
            gateway.register_host(host)
        link = read_code(host, shared=True) if "shared" in kind and ("reverse" not in kind or "gaps" in kind) else None
        for idx in range(1, count+1):
            guest = launch("guest", idx)
            if link:
                guest.stdin.write(link)
                guest.stdin.flush()
            if "reverse" in kind:
                forward(guest, host)
                continue
            if link:
                continue
            forward(guest, host)
            forward(host, guest)
            if kind in ("ice-stun", "ice-deny"):
                forward(guest, host)
                forward(host, guest)
            forward(guest, host)
        result = []
        for p in processes:
            report = p.communicate(timeout=745 if env.get("NEXO_TEST_REFRESH") else
                                   50 if env.get("NEXO_TEST_TURN")=="restart" else
                                   175 if env.get("NEXO_TEST_SOAK") else 70 if "delayed" in kind else 35)[0]
            if p.returncode:
                raise RuntimeError(f"ICE {p.args[1]} {p.args[3]} failed, exit 0x{p.returncode & 0xffffffff:08X}")
            result.append(json.loads(report))
        if kind=="ice-deny":
            if not all(v.get("blocked") for v in result):
                raise RuntimeError("Missing host or guest block")
            print("PASS invitation mode, recipient, one correction, blocked until new lobby", flush=True)
        else:
            route = "encrypted bridge" if env.get("NEXO_TEST_BRIDGE") and not env.get("NEXO_TEST_DIRECT") else "direct ICE"
            if env.get("NEXO_TEST_TURN"):
                route = "adaptive ICE"
            route = getattr(gateway, "route_label", route)
            echoes = (990 if env.get("NEXO_TEST_REFRESH") else 265 if env.get("NEXO_TEST_SOAK")
                      else 155 if env.get("NEXO_TEST_TURN")=="restart" else 48)
            print(f"PASS {kind} guests={count} {route} + J-PAKE + DTLS, private roster and {echoes} echoes", flush=True)
        if "shared" in kind:
            ready = [v["verified_ms"] for v in result[1:]]
            start = "guest link created" if "reverse" in kind else "paste"
            print(f"{kind} {start} to verified roster {min(ready)}..{max(ready)} ms", flush=True)
        return {"host": result[0], "guests": result[1:], "password": kind}
    finally:
        for p in processes:
            if p.poll() is None:
                p.terminate()
            p.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path, help="wolfSSL and TF-PSA Win32 installation with include/ and lib/")
    parser.add_argument("--vcvars", type=Path)
    parser.add_argument("--json", type=Path)
    parser.add_argument("--legacy-local", action="store_true", help="Also exercise retired test-only direct link formats")
    parser.add_argument("--stun", action="store_true", help="Also gather candidates via Cloudflare STUN")
    parser.add_argument("--delayed", action="store_true", help="Hold the shared host offline through the first 30 seconds")
    args = parser.parse_args()
    if (args.stun or args.delayed) and not args.legacy_local:
        parser.error("--stun and --delayed require the --legacy-local regression fixture")
    results = {}
    with tempfile.TemporaryDirectory(prefix="nexo-secure-") as out:
        work = Path(out)
        env = compiler_environment(work, args.vcvars)
        for mode in ("SP", "MP"):
            env.update(BO1_N4_QA="1", NEXO_QA_LAN=mode)
            binary = compile_fixture(work, args.sdk.resolve(), env, mode, legacy_local=args.legacy_local)
            results[mode] = []
            if args.legacy_local:
                results[mode] = [direct(binary, env, k) for k in ("ice-open", "ice-long", "ice-gaps")]
                direct(binary, env, "ice-deny")
                results[mode].append(direct(binary, env, "ice-long", 3))
                results[mode].append(direct(binary, env, "ice-shared-long", 3))
                results[mode].append(direct(binary, env, "ice-shared-gaps-long"))
                results[mode].append(direct(binary, env, "ice-shared-reverse-long"))
                results[mode].append(direct(binary, env, "ice-shared-reverse-gaps-long"))
                if args.delayed:
                    results[mode].append(direct(binary, env, "ice-shared-delayed"))
                if mode == "MP":
                    results[mode].append(direct(binary, env, "ice-shared", 17))
                if args.stun:
                    results[mode].append(direct(binary, env, "ice-shared-reverse-stun"))
                    results[mode].append(direct(binary, env, "ice-shared-stun", 2))
                    results[mode].append(direct(binary, env, "ice-stun"))
            for kind, size in (("open", 1), ("long", 3)):
                result = session(binary, env, kind, size)
                results[mode].append(result)
                peers = [result["host"], *result["guests"]]
                maxima = {key: max(peer[key] for peer in peers) for key in
                          ("tick_max_us", "receive_max_us", "send_max_us")}
                print(f"PASS {mode} {kind} guests={size}, 48 echoes each, {maxima}", flush=True)
    if args.json:
        args.json.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
