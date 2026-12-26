#!/usr/bin/env python3
"""Build build/recomp/wf.exe and wf.pdb from src/ alone, for reccmp.

Every source file is compiled from the cp932 mirror with the game's flags
plus /Z7 (debug info in the objects; it does not change the generated code),
and the objects are linked by LINK 7.10 from config/link.txt, in the
original's unit order, with /DEBUG and, like the original, /OPT:ICF. Unlike
build/wf.exe (tools/link.py), no code or data comes from the original exe:
functions, vtables and strings are all the compiler's, so `reccmp` compares
what the source really produces. Only the order of the library references
does, from the first blob: run tools/mkblobs.py first.

usage: build_recomp.py [--no-link | --link-only]
"""
import os
import re
import struct
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from compare import CL_LOCALE, LIB_INCLUDES, SJIS_DIR, SRC_DIR, mirror_sources  # noqa: E402
from wfcommon import ROOT as REPO, BUILD, VC71, Coff, run_wine, vc71_env, winpath  # noqa: E402

CFLAGS = ["/nologo", "/c", "/O2", "/GX", "/GS", "/W3", "/Z7"]
OUT = os.path.join(BUILD, "recomp")
OBJDIR = os.path.join(OUT, "obj")
# Game symbols, strings and constants: not operator new and delete or the array iterators.
GAME_SYMBOL = re.compile(r"DAT_|__real@|\?(?!\?[23]@|\?_[LM]@)")


def sources():
    out = []
    for root, _, files in os.walk(SRC_DIR):
        for f in sorted(files):
            if f.endswith(".cpp"):
                out.append(os.path.join(root, f))
    return sorted(out)


def obj_path(src):
    rel = os.path.relpath(src, SRC_DIR)
    return os.path.join(OBJDIR, os.path.splitext(rel)[0].replace(os.sep, "_") + ".obj")


def compile_all():
    os.makedirs(OBJDIR, exist_ok=True)
    mirror_sources()
    incs = [SJIS_DIR] + [os.path.join(BUILD, "lib", "src", d) for d in LIB_INCLUDES]
    env = dict(vc71_env(), **CL_LOCALE)

    def compile_one(src):
        rel = os.path.relpath(src, SRC_DIR)
        obj = obj_path(src)
        sjis = os.path.join(SJIS_DIR, rel)
        args = CFLAGS + ["/I" + winpath(i) for i in incs] + [
            "/Fo" + winpath(obj), winpath(sjis)]
        rc, out = run_wine(f"{VC71}/bin/cl.exe", args, env, cwd=OUT, check=False)
        lines = [ln for ln in out.splitlines() if ln.strip() and ln.strip() != os.path.basename(src)]
        if lines:
            print("\n".join(lines))
        if rc != 0:
            raise SystemExit(f"cl failed for {rel}")
        fix_debug_info(obj)
        return obj

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        return list(pool.map(compile_one, sources()))


def source_path_patch():
    """The (old, new) bytes that make the debug info name src/ instead of the
    cp932 mirror cl compiled: reccmp finds a function's annotation by the file
    and line its PDB gives. The mirror has the same lines, and the new path is
    padded with ".\\" to the same length (Windows drops those), so no offset
    in the object changes."""
    common = os.path.commonpath([SJIS_DIR, SRC_DIR])
    old = winpath(SJIS_DIR)[len(winpath(common)):].lstrip("\\") + "\\"
    new = winpath(SRC_DIR)[len(winpath(common)):].lstrip("\\") + "\\"
    pad = len(old) - len(new)
    if pad < 0:
        raise SystemExit("the cp932 mirror's path must not be shorter than src/'s")
    new += ".\\" * (pad // 2) + "\\" * (pad % 2)
    return old.encode(), new.encode()


def fix_debug_info(path):
    """Points the file names in the objects' debug info at src/
    (source_path_patch), in place."""
    old, new = source_path_patch()
    with open(path, "r+b") as f:
        d = bytearray(f.read())
        nsec = struct.unpack_from("<H", d, 2)[0]
        changed = False
        for i in range(nsec):
            hdr = 20 + i * 40
            if bytes(d[hdr:hdr + 8]).rstrip(b"\0") != b".debug$S":
                continue
            size, ptr = struct.unpack_from("<II", d, hdr + 16)
            if size < 4 or struct.unpack_from("<I", d, ptr)[0] != 4:
                continue
            body = bytes(d[ptr:ptr + size])
            for case in (old, old.lower()):
                if case in body:
                    body = body.replace(case, new)
            if body != bytes(d[ptr:ptr + size]):
                d[ptr:ptr + size] = body
                changed = True
        if changed:
            f.seek(0)
            f.write(d)


def object_order(objs):
    """The objects in the original's unit order (config/splits.txt), so the
    recompiled exe's layout follows the original's; any others go last."""
    from splits import load_splits
    by_src = {os.path.normcase(os.path.relpath(o, OBJDIR)): o for o in objs}
    out = []
    for u in load_splits().units:
        if not u.src:
            continue
        rel = os.path.relpath(os.path.join(REPO, u.src), SRC_DIR)
        key = os.path.normcase(os.path.splitext(rel)[0].replace(os.sep, "_") + ".obj")
        obj = by_src.get(key)
        if obj and obj not in out:
            out.append(obj)
    return out + [o for o in objs if o not in out]


def write_library_references():
    """An object without code that only lists the library and import symbols the
    original refers to, in its order: those of the first blob (tools/mkblobs.py).
    LINK then takes the same library objects in the same order as for
    build/wf.exe, also the ones that only code dropped by /OPT:REF needed."""
    from coffwriter import ObjectWriter
    from splits import load_splits
    blob = os.path.join(BUILD, "blobs", load_splits().units[0].name + ".obj")
    if not os.path.exists(blob):
        raise SystemExit(f"{blob} is missing: run tools/mkblobs.py first")
    with open(blob, "rb") as f:
        coff = Coff(f.read(), blob)
    w = ObjectWriter()
    for y in coff.symlist:
        if y["cls"] == 2 and y["section"] == 0 and not GAME_SYMBOL.match(y["name"]):
            w.undef_key[y["name"]] = len(w.phantoms)
            w.phantoms.append(y["name"])
    path = os.path.join(OUT, "library_references.obj")
    with open(path, "wb") as f:
        f.write(w.build())
    return path


def link(objs):
    """Links with LINK 7.10 and config/link.txt, as tools/link.py does, plus
    /DEBUG (which needs msobj71.dll next to link.exe)."""
    import build_res
    import link as linker
    res = os.path.join(BUILD, "wf.res")
    if not os.path.exists(res):
        build_res.build(res)
    exe = os.path.join(OUT, "wf.exe")
    pdb = os.path.join(OUT, "wf.pdb")
    for old in (exe, pdb):
        if os.path.exists(old):
            os.remove(old)
    # /DEBUG turns /OPT:ICF off unless it is given.
    # The objects ask for LIBC, cl's default; the original has only LIBCMT.
    linker.link(exe, ["/OPT:ICF", "/DEBUG", "/PDB:" + winpath(pdb), "/NODEFAULTLIB:LIBC"],
                [write_library_references()] + object_order(objs))
    write_reccmp_files(exe)
    print(f"wrote {exe} and wf.pdb")


def write_reccmp_files(exe):
    """reccmp-user.yml (the original) at the root, reccmp-build.yml (the
    recompiled exe) in build/recomp."""
    with open(os.path.join(REPO, "reccmp-user.yml"), "w") as f:
        f.write(f"targets:\n  WF:\n    path: {os.path.join(REPO, 'orig', 'wf.exe')}\n")
    with open(os.path.join(OUT, "reccmp-build.yml"), "w") as f:
        f.write(f"project: {REPO}\ntargets:\n  WF:\n    path: {exe}\n"
                f"    pdb: {os.path.join(OUT, 'wf.pdb')}\n")


def main():
    objs = [obj_path(s) for s in sources()] if "--link-only" in sys.argv else compile_all()
    if "--no-link" not in sys.argv:
        link(objs)


if __name__ == "__main__":
    main()
