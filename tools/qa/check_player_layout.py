"""Measure the actual NEXO QA screenshots. No OCR and no image rewriting."""
from pathlib import Path
import argparse
from PIL import Image

LANGUAGES = set("english spanish-419 french german italian pt-BR nl tr polish russian uk korean japanese zh-CN".split())


def spans(points, aperture):
    groups = []
    for x in points:
        if not groups or x - groups[-1][1] > aperture:
            groups.append([x,x])
        else:
            groups[-1][1] = x
    return groups


def measure(path, story):
    with Image.open(path) as im:
        w,h = im.size
        x0,y0,u = w/2,h/2,h/480
        p = im.load()
        low,high = round(x0-75*u),round(x0+265*u)
        def scan(top,bottom,amber=False,vertical=False):
            lines=set()
            for y in range(round(y0+top*u),round(y0+bottom*u)):
                for x in range(low,high):
                    r,g,b = p[x,y][:3]
                    if (r>159 and r-b>110 and g-b>60) if amber else (min(r,g,b)>184 and max(r,g,b)-min(r,g,b)<14):
                        lines.add(y if vertical else x)
            return spans(sorted(lines), 1 if vertical else round(6.5*u))
        def expect(groups,count,margins):
            if len(groups)!=count:
                raise ValueError(f"expected {count} groups, got {groups}")
            gaps = [b[0]-a[1]-1 for a,b in zip(groups,groups[1:])]
            spare=min(groups[0][0]-low,high-groups[-1][1]-1)
            if spare<3*u or min(gaps)<margins*u:
                raise ValueError(f"border={spare} gaps={gaps}")
            return min(gaps)/u,spare/u
        head,pitch = (.5,17) if story else (19,15)
        labels=scan(head-8,head+8,True)
        heading,margin=expect(labels,3,6)
        gaps=[]
        vertical=[]
        for n in range(5):
            start=head+10+pitch*n
            line=scan(start,start+pitch-.1)
            gap,inset=expect(line,3,6)
            margin=min(margin,inset)
            gaps.append(gap)
            for j in (1,2):
                if abs(sum(labels[j])-sum(line[j]))>4*u:
                    raise ValueError(f"heading offset, column {j}: {labels[j]}, {line[j]}")
            stripe=scan(start,start+pitch-.1,vertical=True)
            vertical.append((stripe[0][0],stripe[-1][1]))
        # Left anchors are shared with the help sentence, and the source
        # caption should share a centre with Campaign and an edge with values.
        desc=head-17.5
        helpLine=scan(desc-7,desc+7)
        camp=head+20+5*pitch
        cap=scan(camp-8,camp+8,True)
        label=scan(camp-8,camp+8)
        titleY=scan(camp-8,camp+8,True,True)
        tagY=scan(camp-8,camp+8,False,True)
        if not all((cap,label,helpLine,titleY,tagY)):
            raise ValueError("campaign or help text missing")
        axis=[labels[0][0],helpLine[0][0],cap[0][0]]
        if max(axis)-min(axis)>2.1*u:
            raise ValueError(f"left edges {axis}")
        if abs((titleY[0][0]+titleY[-1][-1])-(tagY[0][0]+tagY[-1][-1]))>3.25*u:
            raise ValueError(f"campaign and profile centres {titleY} {tagY}")
        if abs(label[-1][-1]-(high-10*u))>2.5*u or label[0][0]-cap[-1][-1]<6*u:
            raise ValueError(f"right edges {label} {cap}")
        rows=min(b[0]-a[1]-1 for a,b in zip(vertical,vertical[1:]))/u
        if rows<1.5:
            raise ValueError(f"too little space between baselines: {rows}")
        if not story:
            rank=scan(-134,-117,True)
            points=scan(-134,-117)
            if len(rank)!=2 or len(points)!=2:
                raise ValueError(f"rank or currency groups {rank}, {points}")
            gap,inset=expect(rank+points,4,6)
            margin=min(margin,inset)
            gaps.append(gap)
        return (w,h), [heading,min(gaps),margin,rows]


def run(root,prefix,story):
    files={p.stem.split("numbers_",1)[-1]:p for p in root.glob(prefix+"*numbers_*.png")}
    if set(files)!=LANGUAGES:
        raise SystemExit(f"{prefix}: unexpected or missing captures: {set(files)^LANGUAGES}")
    results=[]
    errors=0
    for lang,path in sorted(files.items()):
        try:
            size,values=measure(path,story)
            results.append(values)
        except ValueError as exc:
            print(lang,exc)
            errors+=1
    if errors:
        raise SystemExit(f"{errors} screenshots need review")
    print(size,len(files),"minimum separations in 480-unit canvas (header, cells, edge, rows)",
          [round(min(col),2) for col in zip(*results)])


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("folder",type=Path)
    parser.add_argument("prefix", help="e.g. menu-1234-")
    parser.add_argument("--story", action="store_true")
    args=parser.parse_args()
    run(args.folder,args.prefix,args.story)
