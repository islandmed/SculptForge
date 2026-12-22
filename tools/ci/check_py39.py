#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every tracked .py under the listed folders runs on Python 3.9 (tools/ci/t0.sh and ctest run it).

    tools/ci/check_py39.py [--root DIR] [FILE_OR_DIR ...]
    tools/ci/check_py39.py --self-test

The CY2026 / CY2027 VFX package jobs (rockylinux 8 / 9, .github/workflows/packages.yml) run the ctest Python tools on the
image's Python 3.9, and branch T0 runs a newer one: 0.15.0 stage failed on `str | None` in a signature (a TypeError when
the def runs, not a syntax error, so compiling the file for 3.9 does not see it either). This reads each file's syntax tree
(stdlib only, about a second for the whole repo) and refuses, with file:line and why:
  1. syntax newer than 3.9 (ast.parse feature_version 3.9: match, except*, ...);
  2. `X | Y` in an isinstance / issubclass type argument; `X | Y` in an annotation Python evaluates (a def's arguments and return, a class or module level `x: T = v`) in a file
     without `from __future__ import annotations`; and `X | None` / `None | X` anywhere (a union written as a value);
  3. a few library names newer than 3.9: a short DENYLIST of known traps, not a compatibility proof (a name it does not list passes) (tomllib, itertools.pairwise, zip(strict=), dataclass(slots=/kw_only=), StrEnum,
     typing.Self / TypeAlias / ParamSpec / ..., datetime.UTC, int.bit_count).
A file that must not run on 3.9 is listed in EXCLUDED with the reason. Exit 0 ok, 1 refused, 2 usage error.
"""
import ast
import os
import subprocess
import sys

ROOTS = ("tools", "scripts", "tests", "addons", "integrations", "python", "examples", "bench")
# path (or folder) -> reason: not run by a 3.9 job
EXCLUDED = {
    "python": "the sculptforge package: pyproject.toml requires Python >= 3.12 and the packages bundle 3.13",
    "examples/python": "examples for that package (Python >= 3.12)",
    "tools/licenses/rust_notices.py": "run by hand by a maintainer (tomllib), no CI job runs it",
}

NEW_MODULES = {"tomllib": "3.11"}
NEW_TYPING = {"Self": "3.11", "TypeAlias": "3.10", "ParamSpec": "3.10", "Concatenate": "3.10", "TypeGuard": "3.10",
              "Never": "3.11", "LiteralString": "3.11", "Required": "3.11", "NotRequired": "3.11", "Unpack": "3.11",
              "TypeVarTuple": "3.11", "assert_never": "3.11", "assert_type": "3.11", "reveal_type": "3.11"}
NEW_ATTRS = {("itertools", "pairwise"): "3.10", ("datetime", "UTC"): "3.11", ("enum", "StrEnum"): "3.11",
             ("asyncio", "TaskGroup"): "3.11", ("asyncio", "timeout"): "3.11", ("hashlib", "file_digest"): "3.11"}
NEW_KWARGS = {("dataclass", "slots"): "3.10", ("dataclass", "kw_only"): "3.10", ("zip", "strict"): "3.10"}


def is_none(n):
    return isinstance(n, ast.Constant) and n.value is None


def is_union(n):
    return isinstance(n, ast.BinOp) and isinstance(n.op, ast.BitOr)


def evaluated_annotations(tree):
    """The annotation nodes Python evaluates when the def / class / module body runs: every def's arguments and return (a def
    nested in a function runs when that function is called), and `x: T` at module or class level (not a function's local one)."""
    out = []
    for n in ast.walk(tree):
        if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef)):
            a = n.args
            out += [x.annotation for x in a.posonlyargs + a.args + a.kwonlyargs + [a.vararg, a.kwarg] if x is not None and x.annotation]
            if n.returns is not None:
                out.append(n.returns)

    def walk(body):
        for st in body:
            if isinstance(st, ast.AnnAssign):
                out.append(st.annotation)
            elif isinstance(st, (ast.If, ast.For, ast.While, ast.With, ast.AsyncWith, ast.AsyncFor)):
                walk(st.body); walk(getattr(st, "orelse", []))
            elif isinstance(st, ast.Try):
                walk(st.body); walk(st.orelse); walk(st.finalbody)
                for h in st.handlers:
                    walk(h.body)
    walk(tree.body)
    for n in ast.walk(tree):  # a class body runs when its statement does, also a class inside a function or an if
        if isinstance(n, ast.ClassDef):
            walk(n.body)
    return out


def annotation_nodes(tree):
    """Every node inside any annotation, evaluated or not (a def's local `x: T` is never run, `X | None` there is fine)."""
    ids = set()
    for n in ast.walk(tree):
        anns = []
        if isinstance(n, ast.AnnAssign):
            anns.append(n.annotation)
        elif isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef)):
            a = n.args
            anns += [x.annotation for x in a.posonlyargs + a.args + a.kwonlyargs + [a.vararg, a.kwarg] if x is not None]
            anns.append(n.returns)
        for ann in anns:
            if ann is not None:
                ids.update(id(m) for m in ast.walk(ann))
    return ids


def postponed(tree):
    return any(isinstance(st, ast.ImportFrom) and st.module == "__future__" and any(a.name == "annotations" for a in st.names)
               for st in tree.body)


def check_source(src, name):
    """[(line, why)] for one file's text."""
    try:
        tree = ast.parse(src, name, feature_version=(3, 9))
    except SyntaxError as e:
        return [(e.lineno or 1, "syntax newer than Python 3.9 (or invalid): " + str(e.msg))]
    bad = []
    if not postponed(tree):
        for ann in evaluated_annotations(tree):
            for n in ast.walk(ann):
                if is_union(n):
                    bad.append((n.lineno, "`X | Y` in an annotation is evaluated on 3.9 (TypeError): use Optional/Union or "
                                          "`from __future__ import annotations`"))
                    break
    in_annotation = annotation_nodes(tree)
    for n in ast.walk(tree):
        if is_union(n) and id(n) not in in_annotation and (is_none(n.left) or is_none(n.right)):
            bad.append((n.lineno, "`X | None` is a TypeError on 3.9 outside postponed annotations: use Optional[X]"))
        elif isinstance(n, ast.Import):
            for a in n.names:
                if a.name.split(".")[0] in NEW_MODULES:
                    bad.append((n.lineno, "%s is Python %s+" % (a.name, NEW_MODULES[a.name.split(".")[0]])))
        elif isinstance(n, ast.ImportFrom):
            m = (n.module or "").split(".")[0]
            if m in NEW_MODULES:
                bad.append((n.lineno, "%s is Python %s+" % (m, NEW_MODULES[m])))
            for a in n.names:
                v = NEW_TYPING.get(a.name) if m in ("typing") else NEW_ATTRS.get((m, a.name))
                if v:
                    bad.append((n.lineno, "%s.%s is Python %s+" % (m, a.name, v)))
        elif isinstance(n, ast.Attribute):
            if isinstance(n.value, ast.Name):
                v = NEW_ATTRS.get((n.value.id, n.attr)) or (NEW_TYPING.get(n.attr) if n.value.id == "typing" else None)
                if v:
                    bad.append((n.lineno, "%s.%s is Python %s+" % (n.value.id, n.attr, v)))
            if n.attr == "bit_count":
                bad.append((n.lineno, "int.bit_count is Python 3.10+"))
        elif isinstance(n, ast.Call):
            f = n.func
            fn = f.id if isinstance(f, ast.Name) else f.attr if isinstance(f, ast.Attribute) else ""
            if fn in ("isinstance", "issubclass") and len(n.args) > 1 and any(is_union(m) for m in ast.walk(n.args[1])):
                bad.append((n.lineno, "%s(x, A | B) is Python 3.10+: pass a tuple (A, B)" % fn))
            for k in n.keywords:
                v = NEW_KWARGS.get((fn, k.arg))
                if v:
                    bad.append((n.lineno, "%s(%s=) is Python %s+" % (fn, k.arg, v)))
    # a dataclass(...) is the same call; a decorator `@dataclass(slots=True)` is an ast.Call inside decorator_list: walked above.
    return sorted(set(bad))


def tracked(root):
    try:
        out = subprocess.run(["git", "-C", root, "ls-files", "-z", "--"] + ["%s/*.py" % r for r in ROOTS] + ["*.py"],
                             capture_output=True, check=True).stdout.decode()
        names = sorted(set(p for p in out.split("\0") if p.endswith(".py")))
        return [p for p in names if p.split("/")[0] in ROOTS or "/" not in p]
    except (OSError, subprocess.CalledProcessError):
        names = []
        for r in ROOTS:
            for d, _, fs in os.walk(os.path.join(root, r)):
                names += [os.path.relpath(os.path.join(d, f), root) for f in fs if f.endswith(".py")]
        return sorted(names)


def run(root, paths):
    files = []
    for p in paths or tracked(root):
        full = os.path.join(root, p)
        if os.path.isdir(full):
            for d, _, fs in os.walk(full):
                files += [os.path.relpath(os.path.join(d, f), root) for f in sorted(fs) if f.endswith(".py")]
        else:
            files.append(p)
    refused = 0
    for p in files:
        if any(p == x or p.startswith(x + "/") for x in EXCLUDED) or not os.path.exists(os.path.join(root, p)):
            continue
        with open(os.path.join(root, p), encoding="utf-8", errors="replace") as f:
            for line, why in check_source(f.read(), p):
                print("%s:%d: %s" % (p, line, why))
                refused += 1
    print("check_py39: %d files, %s" % (len(files), "%d refused" % refused if refused else "ok"))
    return 1 if refused else 0


def self_test():
    ok = "from __future__ import annotations\n\ndef f(a: int | None = None) -> str | None:\n    x: int | None = None\n    return None\n"
    cases = [
        (ok, 0),
        ("x: int | None = None\n", 1),
        ("def f(a: str | None): pass\n", 1),
        ("def f() -> int | str: pass\n", 1),
        ("class C:\n    y: int | None = None\n", 1),
        ("def f():\n    x: int | None = None\n    return 1\n", 0),
        ("def f():\n    def g(a: int | None = None): pass\n", 1),  # a nested def's annotations run when f is called  # a local annotation is never evaluated
        ("import typing\nx: typing.Optional[int] = None\ndef g(a: list[int] | None = None): pass\n", 1),
        ("def f():\n    class C:\n        y: int | None = None\n", 1),
        ("isinstance(x, int | None)\n", 1),
        ("isinstance(x, int | str)\n", 1),
        ("isinstance(x, (int, str))\nprint(1 | 2)\n", 0),
        ("match x:\n    case 1: pass\n", 1),
        ("import tomllib\n", 1),
        ("from typing import Self\n", 1),
        ("import itertools\nitertools.pairwise([1])\n", 1),
        ("zip(a, b, strict=True)\n", 1),
        ("from dataclasses import dataclass\n@dataclass(slots=True)\nclass A: pass\n", 1),
        ("from typing import Optional\ndef f(a: Optional[int] = None) -> list[int]: return []\nprint(1 | 2)\n", 0),
    ]
    bad = 0
    for src, want in cases:
        got = 1 if check_source(src, "case.py") else 0
        if got != want:
            print("self-test FAILED (want %d): %r" % (want, src)); bad += 1
    print("check_py39 self-test: %s" % ("FAILED" if bad else "ok (%d cases)" % len(cases)))
    return 1 if bad else 0


def main(argv):
    root = "."; paths = []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--self-test":
            return self_test()
        if a == "--root" and i + 1 < len(argv):
            root = argv[i + 1]; i += 2; continue
        if a.startswith("-"):
            print(__doc__); return 2
        paths.append(a); i += 1
    return run(root, paths)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
