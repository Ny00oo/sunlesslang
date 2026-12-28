"""Run two SLB programs with the same explicit grants and compare VM profiles."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import jsonschema

ROOT = Path(__file__).resolve().parents[1]
VM = Path(os.environ.get("SUNLESS", ROOT / "sunless")).resolve()


def schema(name):
    data = json.loads((ROOT / "spec/profile" / (name+".schema.json")).read_bytes())
    return jsonschema.Draft202012Validator(data)


PROFILE, TRACE, REPORT = map(schema, ("v1", "v2", "compare"))
METRICS = ("instructions calls max_depth memory.peak_bytes memory.allocations memory.slice_bytes "
           "files.read_at_calls files.direct_bytes files.probe_bytes files.readers_opened files.file_resizes").split()


def digest(data):
    return hashlib.sha256(data).hexdigest()


def prepare(source, target):
    if Path(source).suffix == ".slb":
        with open(source,"rb") as src, open(target,"xb") as dst:
            shutil.copyfileobj(src,dst)
    else:
        subprocess.run([VM,"build",source,target],check=True,capture_output=True,timeout=120)
    subprocess.run([VM,"verify",target],check=True,capture_output=True,timeout=30)
    return digest(Path(target).read_bytes())


def validate(profile, entry, status, trace=False):
    (TRACE if trace else PROFILE).validate(profile)
    funcs = profile["functions"]
    if (profile["entry"] != entry or profile["status"] != status or
        profile["trapped"] != (status==4) or profile["memory"]["live_bytes"] or
        sum(row["entries"] for row in funcs) != profile["calls"]+1 or
        sum(row["instructions"] for row in funcs) != profile["instructions"]):
        raise ValueError("inconsistent profile totals")
    if trace:
        fail = profile["failure"]
        if bool(fail) != (status==4) or (fail and (
                fail["frames"][-1]["function"] != entry or
                fail["instructions"] != profile["instructions"] or
                fail["max_depth"] != profile["max_depth"] or len(fail["frames"])>fail["max_depth"])):
            raise ValueError("inconsistent failure trace")


def execute(module, sha, entry, args, grants, trace=False):
    env = dict(os.environ, SUNLESS_PROFILE="json-v2" if trace else "json")
    p = subprocess.run([VM,*grants,"exec",module,entry,*args],capture_output=True,timeout=90,env=env)
    if p.returncode not in (0,4) or b"Sanitizer" in p.stderr or b"runtime error:" in p.stderr:
        raise ValueError("cannot execute case")
    rows = [json.loads(x) for x in p.stderr.splitlines() if x.startswith(b"{")]
    if len(rows)!=1:
        raise ValueError("missing VM profile")
    profile = rows[0]
    validate(profile,entry,p.returncode,trace)
    import re
    match = re.search(rb"SL-R\d{3}",p.stderr)
    info = dict(module_sha256=sha, stdout_sha256=digest(p.stdout), status=p.returncode,
                trapped=profile["trapped"], error=match.group().decode() if match else None)
    return info,p.stdout,profile


def metric(profile, key):
    for part in key.split("."):
        profile = profile[part]
    return profile


def grants(folder, fixture, console):
    flags = ["--allow","console.write"] if console else []
    if fixture is None:
        return flags,None
    data = Path(fixture).read_bytes()
    target = folder / "data"
    target.mkdir()
    (target/"input").write_bytes(data)
    return flags+["--allow-read",target],digest(data)


def delta(x,y):
    return dict(before=x,after=y,delta=y-x)


def compare(before,after,entry,args,fixture=None,console=False):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        flags,sha = grants(root,fixture,console)
        results = []
        for i,src in enumerate((before,after)):
            path = root / f"{i}.slb"
            results.append(execute(path,prepare(src,path),entry,args,flags))
    (a,x,p),(b,y,q) = results
    metrics,functions,up,down = {},[],[],[]
    if x!=y or a["error"]!=b["error"] or a["status"]!=b["status"]:
        result = "behavior_changed"
    elif a["trapped"]:
        result = "trapped"
    else:
        for key in METRICS:
            value = delta(metric(p,key),metric(q,key))
            metrics[key] = value
            if value["delta"]:
                (up if value["delta"]>0 else down).append(key)
        left,right = ({row["name"]:row for row in z["functions"] if row["entries"]} for z in (p,q))
        for name in sorted(left.keys()|right.keys()):
            old,new = left.get(name,{}),right.get(name,{})
            if old!=new:
                state = "absent" if not new else "entered" if not old else "changed"
                functions.append(dict(name=name,state=state,**{
                    k:delta(old.get(k,0),new.get(k,0)) for k in ("entries","instructions")}))
        result = ("mixed" if up and down else "increased" if up else "decreased" if down else
                  "redistributed" if functions else "unchanged")
    data = dict(schema="sunless.vm.compare.v1",entry=entry,
                args_sha256=digest(json.dumps(args,ensure_ascii=False,separators=(",",":")).encode()),
                input_sha256=sha,before=a,after=b,metrics=metrics,functions=functions,
                increases=up,decreases=down,result=result)
    REPORT.validate(data)
    return data


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--fail-on-increase",action="store_true")
    parser.add_argument("--console",action="store_true")
    parser.add_argument("--input")
    for key in ("before","after","entry"):
        parser.add_argument(key)
    parser.add_argument("args",nargs="*")
    ns=parser.parse_args()
    try:
        report=compare(ns.before,ns.after,ns.entry,ns.args,ns.input,ns.console)
    except (OSError,ValueError,subprocess.SubprocessError,jsonschema.ValidationError) as e:
        print(e,file=sys.stderr)
        sys.exit(2)
    print(json.dumps(report))
    sys.exit({"behavior_changed":1,"trapped":4}.get(report["result"],
             3 if ns.fail_on_increase and report["increases"] else 0))
