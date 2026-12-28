"""Privacy-preserving output comparison. Excerpts require explicit opt-in."""
def stdout_diff(expected, actual, show=False):
    if expected == actual:
        return None
    offset = next((i for i,(a,b) in enumerate(zip(expected,actual)) if a != b),
                  min(len(expected),len(actual)))
    prefix = expected[:offset].decode("utf8","ignore")
    pos = len(prefix)
    kind = "shorter" if offset == len(actual) else "longer" if offset == len(expected) else "different"
    excerpt = None
    if show:
        x,y = (s.decode("utf8","replace") for s in (expected,actual))
        a,b = max(0,pos-16),pos+17
        excerpt = dict(expected=x[a:b], actual=y[a:b], focus=pos-a, left_clipped=a>0,
                       expected_clipped=len(x)>b, actual_clipped=len(y)>b)
    return dict(byte_offset=offset, line=prefix.count("\n")+1, column=len(prefix.split("\n")[-1])+1,
                kind=kind, expected_bytes=len(expected), actual_bytes=len(actual), excerpt=excerpt)


def diagnose(case, output, trap, show=False):
    diff = stdout_diff(case["stdout"].encode(), output, show)
    change = None if case.get("trap")==trap else dict(expected=case.get("trap"), actual=trap)
    return dict(stdout=diff, trap=change) if change or diff else None
