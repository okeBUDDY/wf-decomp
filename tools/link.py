#!/usr/bin/env python3
"""Link build/wf.exe from game unit objects, rebuilt libraries, libcmt and the
PlatformSDK import libraries with LINK 7.10, using config/link.txt.

For each unit in config/splits.txt the compiled object build/obj/<unit>.obj
is used when the unit has a src= and was built, else build/blobs/<unit>.obj.
usage: link.py [--no-verify]
"""
import os
import sys

from splits import load_splits
from wfcommon import BUILD, CONFIG, VC71, expand_dirs, run_wine, wine_env, winpath


def unit_objects():
    sp = load_splits()
    objs = []
    for u in sp.units:
        cand = os.path.join(BUILD, "obj", u.name + ".obj")
        if u.src and os.path.exists(cand):
            objs.append(cand)
        else:
            objs.append(os.path.join(BUILD, "blobs", u.name + ".obj"))
    return objs


def link(out=None, extra=(), objs=None):
    """objs replaces the unit objects of {OBJS} (tools/build_recomp.py)."""
    out = out or os.path.join(BUILD, "wf.exe")
    objs = unit_objects() if objs is None else objs
    args = []
    for line in open(os.path.join(CONFIG, "link.txt")):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        if line == "{OBJS}":
            args += [winpath(o) for o in objs]
        elif line == "wf.res":
            args.append(winpath(os.path.join(BUILD, "wf.res")))
        elif line.startswith("{"):
            args.append(winpath(expand_dirs(line)))
        else:
            args.append(line)
    args += ["/OUT:" + winpath(out), "/MAP:" + winpath(os.path.splitext(out)[0] + ".map")]
    args += list(extra)
    env = wine_env([], [f"{VC71}/lib", f"{VC71}/PlatformSDK/Lib", os.path.join(BUILD, "lib")])
    rc, txt = run_wine(f"{VC71}/bin/link.exe", args, env, check=False)
    if txt.strip():
        print(txt.strip())
    if rc != 0:
        raise SystemExit(f"link failed ({rc})")
    return out


def main():
    import build_res
    build_res.build(os.path.join(BUILD, "wf.res"))
    out = link()
    print("linked", out)
    if "--no-verify" not in sys.argv:
        import verify
        sys.argv = ["verify.py", out]
        sys.exit(verify.main())


if __name__ == "__main__":
    main()
