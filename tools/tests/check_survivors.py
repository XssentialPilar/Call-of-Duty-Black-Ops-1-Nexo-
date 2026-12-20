"""Validate an isolated Solo run from the server log, through its first round restart."""
import argparse
import re
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("path", type=Path)
p.add_argument("--count", type=int, choices=range(1,4), default=3)
p.add_argument("--skill", choices=("easy", "normal", "hard", "fu"), default="fu")
p.add_argument("--map", choices=("kino", "five"))
p.add_argument("--rescue", choices=("host", "any", "optional"), default="host")
p.add_argument("--tactics", action="store_true", help="Require live knife, evade, line-of-fire and formation decisions")
args = p.parse_args()
assert __debug__, "Run without -O"
names = {
    "kino": {"dempsey":"Tank Dempsey", "nikolai":"Nikolai Belinski",
             "takeo":"Takeo Masaki", "richtofen":"Edward Richtofen"},
    "five": {"jfk":"John F. Kennedy", "kennedy":"John F. Kennedy",
             "nixon":"Richard Nixon", "castro":"Fidel Castro", "mcnamara":"Robert McNamara"},
}
seats = set(range(2,args.count+2))
times, players, joins = {}, {}, []
for line in args.path.read_text().splitlines():
    if line.startswith("join "):
        if times:
            break
        m = re.fullmatch(r"join time=(\d+) max=4 slot=([123]) skill=(\w+)",line)
        assert m and m[3]==args.skill, line
        joins.append((int(m[1]),int(m[2])))
        continue
    match = re.match(r"(\d+) J(\d+) ", line)
    if not match:
        continue
    time, seat = map(int,match.groups())
    assert seat in seats, line
    values = {k:int(v) for k,v in re.findall(r"(\w+)=(-?\d+)",line)}
    if values["pm"] == 5:
        break
    times.setdefault(time,{})[seat] = values
    cast = re.search(r"body=(\S+) name=(.*)$",line)
    if args.map and cast:
        assert any(token in cast[1] and cast[2]==name for token,name in names[args.map].items()), line
        players[seat]=cast[2]

assert len(joins)==args.count and len({t for t,_ in joins})==1, joins
assert [seat for _,seat in joins]==list(range(1,args.count+1)), joins
if args.map:
    assert set(players)==seats and len(set(players.values()))==args.count, players
live = {t:row for t,row in times.items() if set(row)==seats}
assert live and all(any(row[k]["walk"]>0 for row in live.values()) for k in seats)
samples = [v for row in live.values() for v in row.values()]
assert any(v["kills"]>0 and v["shots"]>0 for v in samples), "No confirmed bot kill"
if args.tactics:
    for key in ("held","knives","spread","evade"):
        assert any(v[key]>0 for v in samples), key
    assert any(len({v["target"] for v in row.values() if v["target"]>=0})>=2 for row in live.values())
rescued = set()
for t,row in live.items():
    for medic,sample in row.items():
        patient=sample["rescue"]+1
        if not patient or sample["hp"]<=1 or sample["gun"]!={"five":82,"kino":85,None:85}[args.map]:
            continue
        assert patient!=medic and patient in seats|{1}
        def health(frame):
            return frame[patient]["hp"] if patient>1 else frame[medic]["host"]
        if health(row)==1 and any(health(r)==100 for u,r in live.items() if 0<u-t<=5000):
            rescued.add((medic,patient))
if args.rescue=="host":
    assert any(patient==1 for _,patient in rescued), "No completed rescue of P1"
elif args.rescue=="any":
    assert rescued, "No observed recovery"
print("PASS", args.skill, players or sorted(seats), "Observed recoveries", sorted(rescued))
