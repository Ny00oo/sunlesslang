"""Resolve checked v3 failure frames against an offline map and trusted source root."""
from pathlib import Path
import compare

SCHEMA = compare.schema("source-map")


def sources(mapping,root):
    text,issues={},[]
    for source in mapping["sources"]:
        name=source["file"]
        if not name or "\\" in name or ":" in name or any(x in ("",".","..") for x in name.split("/")):
            raise ValueError("invalid source path")
        if source["builtin"]:
            continue
        path=Path(root)
        try:
            for part in name.split("/"):
                path=path/part
                if path.is_symlink():
                    raise OSError()
            if not path.is_file():
                raise OSError()
            data=path.read_bytes()
        except OSError:
            issues.append(dict(file=name,reason="unavailable"))
            continue
        if compare.digest(data)!=source["sha256"]:
            issues.append(dict(file=name,reason="stale"))
        else:
            text[name]=data.decode("utf8").splitlines()
    return text,issues


def resolve(mapping,module,report,root,role="candidate",show=False):
    sha=compare.digest(Path(module).read_bytes())
    if not SCHEMA.is_valid(mapping) or sha!=mapping["module_sha256"] or sha!=report[role+"_sha256"]:
        raise ValueError("map/module mismatch")
    text,issues=sources(mapping,root)
    cases=[]
    for row in report["cases"]:
        failure=(row[role] or {}).get("failure")
        if not failure:
            continue
        frames=[]
        for frame in failure["frames"]:
            pc=frame["pc"]
            fn=next((x for x in mapping["functions"] if x["start"]<=pc<x["stop"]),None)
            if (not fn or fn["name"]!=frame["function"] or pc>=len(mapping["positions"]) or
                mapping["positions"][pc]!=[frame["line"],frame["column"]] or
                fn["source"]>=len(mapping["sources"])):
                raise ValueError("frame mismatch")
            source=mapping["sources"][fn["source"]]
            if "." in fn["name"] and not fn["name"].startswith(source["module"]+"."):
                raise ValueError("wrong module")
            item=dict(frame,file=source["file"],builtin=source["builtin"])
            if show and not issues and not source["builtin"]:
                item.update(excerpt=text[source["file"]][frame["line"]-1],first_column=1)
            frames.append(item)
        cases.append(dict(id=row["id"],code=failure["code"],frames=frames))
    return dict(schema="sunless.locations.v1",module_sha256=sha,role=role,
                verified=not issues,issues=issues,cases=cases)
