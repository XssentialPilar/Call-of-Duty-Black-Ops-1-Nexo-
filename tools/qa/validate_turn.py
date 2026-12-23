"""Real TURN/UDP on loopback with a deliberately unreachable room address.
The only changed dependency is a throwaway test copy with a packet filter.
The shipping libraries, credentials and the real Windows clipboard are unused.
"""
import argparse
import contextlib
import heapq
import os
from pathlib import Path
import secrets
import select
import shutil
import socket
import subprocess as sp
import tempfile
import threading
import time

from validate_secure_lan import CLIENT, compiler_environment, compile_fixture, direct
from validate_bridge import Relay

HERE = Path(__file__).resolve().parent


def build(work, sdk, env, modes):
    source = sdk.parents[1] / "ice/source"
    standalone = work / "test-ice"
    if not standalone.exists():
        shutil.copytree(source, standalone, ignore=shutil.ignore_patterns(".git", "build"))
    original = (source / "src/udp.c").read_text()
    start = "const addr_record_t *dst) {\n#ifndef __linux__"
    if original.count(start) != 1:
        raise RuntimeError("Expected the pinned libjuice 1.7.6 source")
    # Simulate a firewall allowing only the assigned TURN server. A reply
    # must pass through the real allocation. Do not change the production SDK.
    replacement = """const addr_record_t *dst) {
    const char *gate = getenv("NEXO_TEST_TURN_PORT");
    if(gate) {
        unsigned port = addr_get_port((const struct sockaddr *)&dst->addr);
        if (port != (unsigned)atoi(gate) && port != udp_get_port(sock))
            return (int)size;
    }
#ifndef __linux__"""
    (standalone / "src/udp.c").write_text("#include <stdlib.h>\n" + original.replace(start, replacement))
    out = work / "build-ice"
    sp.run(["cmake", "-S", standalone, "-B", out, "-G", "Visual Studio 18 2026", "-A", "Win32",
            "-DNO_TESTS=ON", "-DNO_SERVER=OFF", "-DBUILD_SHARED_LIBS=OFF"], check=True)
    sp.run(["cmake", "--build", out, "--config", "Release", "--target", "juice"], check=True)
    ice = out / "Release/juice.lib"
    compiler = shutil.which("cl.exe", path=next(v for k,v in env.items() if k.upper()=="PATH"))
    sp.run([compiler, "/nologo", "/MD", "/EHsc", "/std:c++20", "/O2", f"/I{CLIENT}",
            HERE / "path_policy.cpp", "/Fe:path-policy.exe"], check=True, cwd=work, env=env)
    sp.run([work/"path-policy.exe"],check=True,timeout=10)
    sp.run([compiler, "/nologo", "/MD", "/EHsc", "/std:c++20", "/O2", f"/I{source/'include'}",
            HERE / "turn_loopback.cpp", "/Fe:turn-loopback.exe", "/link", ice, "ws2_32.lib",
            "iphlpapi.lib", "bcrypt.lib", "advapi32.lib"], check=True, cwd=work, env=env)
    for mode in modes:
        compile_fixture(work, sdk, env, mode, filtered=True, fixture_ice=ice)


@contextlib.contextmanager
def server(work, env, role):
    local = dict(env)
    if role == "host":
        local["NEXO_TEST_TURN_HOST"] = "1"
    with sp.Popen([work/"turn-loopback.exe"], stdin=sp.PIPE, stdout=sp.PIPE, env=local, text=True) as proc:
        try:
            port = int(proc.stdout.readline())
            assert 1024 <= port <= 65535
            yield proc, port
        finally:
            if not proc.stdin.closed:
                proc.stdin.close()
            if proc.wait(timeout=5):
                raise RuntimeError("Loopback TURN server failed")


@contextlib.contextmanager
def delayed_server(port, switch):
    """Vary the latency of one genuine TURN allocation without dropping UDP."""
    done=threading.Event()
    target=("127.0.0.1",port)
    stats={"slow":0,"normal":0}
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as forward:
        forward.bind(("127.0.0.1",0))
        def pump():
            client=None
            deadline=0
            packets=[]
            counter=0
            while not done.is_set():
                now=time.monotonic()
                if not deadline and switch.is_file():
                    deadline=now+3.0
                while packets and packets[0][0]<=now:
                    _,_,data,dest=heapq.heappop(packets)
                    forward.sendto(data,dest)
                wait=min(.01,max(0,packets[0][0]-now)) if packets else .01
                if not select.select([forward],[],[],wait)[0]:
                    continue
                packet,addr=forward.recvfrom(65535)
                if addr==target:
                    if not client:
                        continue
                    dest=client
                elif addr[0]=="127.0.0.1" and (not client or addr==client):
                    client=addr
                    dest=target
                else:
                    continue
                slow=time.monotonic()<deadline
                stats["slow" if slow else "normal"]+=1
                counter+=1
                heapq.heappush(packets,(time.monotonic()+(.078 if slow else 0),counter,packet,dest))
        worker=threading.Thread(target=pump,daemon=True)
        worker.start()
        try:
            yield forward.getsockname()[1]
            assert worker.is_alive() and stats["slow"]>15 and stats["normal"]>60,stats
            print("Controlled delay, forwarded datagrams",stats,flush=True)
        finally:
            done.set()
            worker.join(timeout=1)


def run(work, mode, scenario, count=1, soak=False):
    env = {k:v for k,v in os.environ.items() if not k.startswith("NEXO_TEST")}
    env.update(BO1_N4_QA="1", NEXO_QA_LAN=mode, NEXO_TEST_BRIDGE="offline",
               NEXO_TEST_TURN=scenario, NEXO_TEST_TURN_PASSWORD=secrets.token_hex(24))
    if soak:
        env["NEXO_TEST_SOAK"]="1"
    if scenario=="refresh":
        env["NEXO_TEST_REFRESH"]="1"
    with (contextlib.ExitStack() as stack, Relay() as relay, tempfile.TemporaryDirectory() as folder,
          socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as silent):
        stop=Path(folder)/"cut"
        silent.bind(("127.0.0.1",0))
        ports={}
        for role in (["guest","host"] if scenario in ("both","cut","recover","latency","soak","refresh","stream","restart") else
                     ["guest"] if scenario in ("guest","mixed") else [] if scenario in ("punch","stream-direct") else ["host"]):
            proc,ports[role]=stack.enter_context(server(work, env, role))
        env["NEXO_TEST_BRIDGE_PORT"]=str(relay.server_address[1])
        if scenario=="denied":
            env["NEXO_TEST_TURN_PASSWORD"]=secrets.token_hex(24)
        if scenario=="latency":
            ports["host"]=stack.enter_context(delayed_server(ports["host"],stop))
            env["NEXO_TEST_SLOW"]=str(stop)
        if scenario in ("recover","latency"):
            env["NEXO_TEST_PATH_TRACE"]="1"
        if scenario in ("cut","restart"):
            env["NEXO_TEST_TURN_STOP"]=str(stop)
            env["NEXO_TEST_TURN_STOPPED"]=str(stop.with_suffix(".done"))
            env["NEXO_TEST_PATH_TRACE"]="1"
            restarted=threading.Event()
            finished=threading.Event()
            def interrupt():
                while not finished.wait(.005):
                    if stop.is_file():
                        proc.stdin.close()
                        proc.wait(timeout=4)
                        stop.with_suffix(".done").touch()
                        if scenario=="restart" and not finished.wait(1):
                            # Rebind the same UDP service with all old allocations gone.
                            local=dict(env,NEXO_TEST_RESTART_PORT=str(ports["host"]))
                            with server(work,local,"host") as (replacement,port):
                                assert port==ports["host"]
                                restarted.set()
                                finished.wait(45)
                                assert replacement.poll() is None
                        break
            thread=threading.Thread(target=interrupt,daemon=True)
            thread.start()

        class Silent:
            next_guest=0
            def port(self,role):
                return silent.getsockname()[1]
            def one_link(self,role):
                if scenario=="mixed" and role=="guest":
                    self.next_guest+=1
                    if self.next_guest==1:
                        return {"NEXO_TEST_TURN":"punch"}
                    override={"NEXO_TEST_TURN_PORT":str(ports[role]), "NEXO_TEST_TURN":"guest"}
                    if self.next_guest==3:
                        override.update(NEXO_TEST_TURN_PASSWORD=secrets.token_hex(24),NEXO_TEST_TURN="denied")
                    return override
                return {"NEXO_TEST_TURN_PORT":str(ports[role])} if role in ports else {}

        try:
            result=direct(work/f"secure-{mode}.exe",env,"ice-shared-long-stun",count,gateway=Silent())
        finally:
            if scenario in ("cut","restart"):
                finished.set()
                thread.join(timeout=6)
        if scenario in ("cut","restart"):
            assert stop.is_file() and proc.poll()==0
            assert not thread.is_alive() and (scenario=="cut" or restarted.is_set())
        assert relay.messages and relay.total>=count+1
        print("PASS",mode,scenario,"accepted [primary, auxiliary, web]", [v["observed"] for v in result["guests"]],
              "guest TURN replies", [v["turn_echoes"] for v in result["guests"]],
              "post-cut ms",max(v["recovery_ms"] for v in result["guests"]),flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("--mode",choices=["MP","SP"])
    parser.add_argument("--work",type=Path)
    parser.add_argument("--reuse",action="store_true")
    parser.add_argument("--repeat",type=int,default=1,
                        help="Repeat a full room and verify every child exits cleanly (1-100)")
    scenarios=["punch","both","host","guest","cut","recover","latency","denied","mixed"]
    parser.add_argument("--case",choices=scenarios+["full","soak","refresh","stream","stream-direct","restart"])
    args=parser.parse_args()
    if not __debug__ or (args.reuse and not args.work):
        parser.error("Use assertions and an explicit --work directory for --reuse")
    if not 1<=args.repeat<=100 or (args.repeat>1 and args.case!="full"):
        parser.error("Use --repeat 1..100 with --case full")
    with tempfile.TemporaryDirectory(prefix="nexo-turn-") as tmp:
        work=(args.work or Path(tmp)).resolve()
        work.mkdir(exist_ok=True)
        modes=[args.mode] if args.mode else ["MP","SP"]
        if not args.reuse:
            build(work,args.sdk.resolve(),compiler_environment(work,None),modes)
        for mode in modes:
            for iteration,case in enumerate(([args.case]*args.repeat if args.case else scenarios),1):
                if args.repeat>1:
                    print(f"Full room {mode} {iteration}/{args.repeat}",flush=True)
                run(work,mode,"both" if case=="full" else case,
                    count=(17 if mode=="MP" else 3) if case=="full" else 3 if case=="mixed" else 1,
                    soak=case in ("soak","refresh"))


if __name__=="__main__":
    main()
