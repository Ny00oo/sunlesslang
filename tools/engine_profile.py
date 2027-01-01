"""Read a Sunless v3 stderr capture without executing the measured program."""
import argparse
import json
from pathlib import Path
import sys


def summary(report):
    if report.get("schema")!="sunless.vm.profile.v3":
        raise ValueError("expected SUNLESS_PROFILE=json-v3")
    e=report["engine"]
    lanes=e["threads"]
    yield f"{report['entry']}  status={report['status']}  threads={len(lanes)}/{e['thread_budget']}"
    yield "Lane   CPU      Wall ms    CPU ms   Idle ms   Gate ms    Tasks"
    for l in lanes:
        cpu=l["cpu_permille"]
        load="n/a" if cpu is None else f"{cpu/10:.1f}%"
        ms="n/a" if l["cpu_ns"] is None else f"{l['cpu_ns']/1e6:.3f}"
        w=l["wait_ns"]
        tasks=sum(t["count"] for t in l["tasks"].values())
        yield (f"{l['lane']:4} {load:>7} {l['wall_ns']/1e6:10.3f} {ms:>9} "
               f"{w['idle']/1e6:9.3f} {w['gate']/1e6:9.3f} {tasks:8}")
    yield "Task           Count   Total ms  Max run ms   Mean queue ms  Max queue ms"
    rows=[]
    for name in lanes[0]["tasks"]:
        items=[l["tasks"][name] for l in lanes]
        count=sum(t["count"] for t in items)
        if not count:
            continue
        run=sum(t["run_ns"] for t in items)
        longest=max(t["max_run_ns"] for t in items)
        queue=sum(t["queue_ns"] for t in items)/count
        worst=max(t["max_queue_ns"] for t in items)
        rows.append((run,name,count,longest,queue,worst))
    for run,name,count,longest,queue,worst in sorted(rows,reverse=True):
        yield (f"{name:12} {count:7} {run/1e6:10.3f} {longest/1e6:11.3f} "
               f"{queue/1e6:15.3f} {worst/1e6:13.3f}")
    r=e["render"]
    yield (f"Frames {r['frame_calls']}  Max Frame call {r['max_frame_ns']/1e6:.3f} ms  "
           f"Draw calls {r['draw_calls']}")
    # Render API timings can include gate contention and worker joins.
    # Rank within each group; never add overlapping intervals together.
    for title,values in (("Render API",{"draw":r["draw_ns"],"Frame":r["frame_ns"]}),
                         ("Main waits",lanes[0]["wait_ns"])):
        ranked=sorted(values.items(),key=lambda x:x[1],reverse=True)
        yield title+" (ms)  "+("  ".join(f"{k}={v/1e6:.3f}" for k,v in ranked if v) or "none")
    m=e["resources"]
    yield (f"Peak bytes  VM={report['memory']['peak_bytes']}  resources={m['peak_bytes']}  "
           f"cached={m['peak_cached_bytes']}")
    yield (f"Cache  hits={m['hits']}  idle_hits={m['idle_hits']}  misses={m['misses']}  "
           f"evictions={m['evictions']}")
    yield (f"Loads  requests={m['async_requests']}  published={m['published']}  "
           f"discarded={m['discarded']}  bytes={m['published_bytes']}")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file",type=Path)
    args=parser.parse_args()
    try:
        raw=args.file.read_bytes()
        encoding="utf-16" if raw.startswith((b"\xff\xfe",b"\xfe\xff")) else "utf-8-sig"
        reports=0
        for line in raw.decode(encoding).splitlines():
            if not line.lstrip().startswith("{"):
                continue
            print("\n".join(summary(json.loads(line))))
            reports+=1
        if not reports:
            raise ValueError("no JSON profile found")
    except (OSError,ValueError,KeyError,IndexError,TypeError,AttributeError) as err:
        print(f"Cannot read profile: {err}",file=sys.stderr)
        return 2
    return 0


if __name__=="__main__":
    sys.exit(main())
