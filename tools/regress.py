"""Run a versioned suite against one prepared candidate and optional baseline."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import jsonschema
import compare
from output_diff import diagnose

SUITE, LEGACY, REPORT, TRACE = map(compare.schema, ("suite","regression","regression-v2","regression-v3"))


def unique(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate key")
    return result


def limits(suite,case):
    merged = {}
    for obj in (suite,case):
        for metric,values in obj.get("limits",{}).items():
            merged.setdefault(metric,{}).update(values)
    return merged


def load(raw, baseline):
    suite = json.loads(raw,object_pairs_hook=unique)
    SUITE.validate(suite)
    ids = set()
    for case in suite["cases"]:
        if case["id"] in ids or any("\0" in a for a in case["args"]):
            raise ValueError("invalid case id or argument")
        ids.add(case["id"])
        if baseline is None and any("max_delta" in v for v in limits(suite,case).values()):
            raise ValueError("delta limits require baseline")
    return suite


def observe(program,case,flags,version,show):
    info,output,profile = compare.execute(*program,case["entry"],case["args"],flags,trace=version==3)
    diff = diagnose(case,output,info["error"],show)
    result = dict(stdout_sha256=info["stdout_sha256"],status=info["status"],
                  trap=info["error"],matched=diff is None)
    if version>=2:
        result["diagnostic"] = diff
    if version==3:
        result["failure"] = profile["failure"]
    return result,profile


def run(suite,candidate,baseline=None,fixture=None,console=False,version=2,show=False):
    if version not in (1,2,3) or (show and version==1):
        raise ValueError("invalid report version")
    raw = Path(suite).read_text(encoding="utf-8")
    config = load(raw,baseline)
    counts = dict.fromkeys(("pass","limit","mismatch","error"),0)
    cases = []
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        flags,sha = compare.grants(root,fixture,console)
        programs = {}
        for role,src in (("candidate",candidate),("baseline",baseline)):
            if src is not None:
                dst = root/(role+".slb")
                programs[role] = dst,compare.prepare(src,dst)
        for case in config["cases"]:
            row = dict(id=case["id"],candidate=None,baseline=None,metrics={},violations=[],error=None)
            profiles = {}
            try:
                for role,program in programs.items():
                    row[role],profiles[role] = observe(program,case,flags,version,show)
                if not all(row[role]["matched"] for role in programs):
                    row["result"]="mismatch"
                else:
                    for key,rules in limits(config,case).items():
                        new = compare.metric(profiles["candidate"],key)
                        old = compare.metric(profiles["baseline"],key) if baseline else None
                        change = None if old is None else new-old
                        row["metrics"][key] = dict(actual=new,baseline=old,delta=change)
                        for kind,value in (("max",new),("max_delta",change)):
                            if kind in rules and value>rules[kind]:
                                row["violations"].append(dict(metric=key,kind=kind,actual=value,limit=rules[kind]))
                    row["result"] = "limit" if row["violations"] else "pass"
            except (ValueError,OSError,jsonschema.ValidationError,subprocess.SubprocessError):
                row.update(result="error",error="VM execution failed")
            counts[row["result"]]+=1
            cases.append(row)
    report = dict(schema=f"sunless.regression.report.v{version}",suite_sha256=compare.digest(raw.encode()),
                  baseline_sha256=programs["baseline"][1] if baseline else None,
                  candidate_sha256=programs["candidate"][1],input_sha256=sha,counts=counts,cases=cases)
    (LEGACY,REPORT,TRACE)[version-1].validate(report)
    return report


if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("suite")
    p.add_argument("candidate")
    p.add_argument("--baseline")
    p.add_argument("--input",dest="fixture")
    p.add_argument("--console",action="store_true")
    p.add_argument("--report-version",dest="version",type=int,default=2)
    p.add_argument("--show-diff",dest="show",action="store_true")
    try:
        report=run(**vars(p.parse_args()))
    except (ValueError,OSError,jsonschema.ValidationError,subprocess.SubprocessError) as error:
        print(error,file=sys.stderr)
        sys.exit(2)
    print(json.dumps(report))
    counts=report["counts"]
    sys.exit(2 if counts["error"] else 1 if counts["mismatch"] else 3 if counts["limit"] else 0)
