#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""The repo's own Python tools must run on Python 3.9: the VFX-platform builds (CY2026/CY2027) and Rocky 9 CI run
them, and a 3.10 idiom only fails there, after a release was staged (0.15.0: `str | None` in an annotation of
tools/release/site_download_names.py; 0.14.x: a match statement). A fast, any-interpreter check, no 3.9 install needed:

  * every file parses with feature_version=(3, 9) (match statements, except*, ...);
  * `A | B` in a function annotation or a module/class-level annotated assignment, in a file without
    `from __future__ import annotations` (evaluated when the def runs: TypeError on 3.9);
  * `A | B` as the 2nd argument of isinstance/issubclass; zip(strict=...); dataclass(slots=/kw_only=...).

Interpreters other than CPython's own, and tools that only run inside another application's Python, are listed in EXCLUDE.
  scripts/check_py39.py [repo root]     fail naming file:line (exit 1)
  scripts/check_py39.py --self-test
"""
import ast
import os
import subprocess
import sys

# Run by another application's interpreter (Blender 3.11+, ComfyUI 3.10+) or the sculptforge package (pyproject: requires-python >= 3.12),
# never by our CI scripts or the VFX builds.
EXCLUDE = ("third_party/", "addons/blender/", "integrations/comfyui/", "examples/python/", "python/", "tests/python/")


def has_future_annotations(tree):
    return any(isinstance(n, ast.ImportFrom) and n.module == "__future__" and any(a.name == "annotations" for a in n.names) for n in tree.body)


def has_bitor(node):
    return node is not None and any(isinstance(n, ast.BinOp) and isinstance(n.op, ast.BitOr) for n in ast.walk(node))


def check_source(src, name="<src>"):
    """List of 'name:line: problem' for one file's text."""
    try:
        tree = ast.parse(src, filename=name, feature_version=(3, 9))
    except SyntaxError as e:
        return [f"{name}:{e.lineno or 0}: not valid Python 3.9 syntax ({e.msg})"]
    out = []
    lazy = has_future_annotations(tree)

    def evaluated_annotations(body, in_func):
        for n in body:
            if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef)):
                a = n.args
                anns = [x.annotation for x in a.posonlyargs + a.args + a.kwonlyargs + ([a.vararg] if a.vararg else []) + ([a.kwarg] if a.kwarg else [])]
                for ann in anns + [n.returns]:
                    if has_bitor(ann):
                        out.append(f"{name}:{ann.lineno}: `A | B` in an annotation is evaluated on 3.9 (TypeError): add `from __future__ import annotations` or use Optional/Union")
                evaluated_annotations(n.body, True)  # nested defs evaluate theirs when the outer runs
            elif isinstance(n, ast.ClassDef):
                evaluated_annotations(n.body, in_func)
            elif isinstance(n, ast.AnnAssign) and not in_func and has_bitor(n.annotation):
                out.append(f"{name}:{n.lineno}: `A | B` in an annotated assignment is evaluated on 3.9: add `from __future__ import annotations` or use Optional/Union")
            elif isinstance(n, (ast.If, ast.Try, ast.With, ast.For, ast.While)):
                for f in ("body", "orelse", "finalbody"):
                    evaluated_annotations(getattr(n, f, []) or [], in_func)
                for h in getattr(n, "handlers", []):
                    evaluated_annotations(h.body, in_func)

    if not lazy:
        evaluated_annotations(tree.body, False)
    for n in ast.walk(tree):
        if isinstance(n, ast.Call):
            fn = n.func.id if isinstance(n.func, ast.Name) else n.func.attr if isinstance(n.func, ast.Attribute) else ""
            kws = {k.arg for k in n.keywords}
            if fn in ("isinstance", "issubclass") and len(n.args) == 2 and has_bitor(n.args[1]):
                out.append(f"{name}:{n.lineno}: `A | B` as the 2nd argument of {fn} needs 3.10: use a tuple")
            if fn == "zip" and "strict" in kws:
                out.append(f"{name}:{n.lineno}: zip(strict=...) needs 3.10")
            if fn == "dataclass" and kws & {"slots", "kw_only"}:
                out.append(f"{name}:{n.lineno}: dataclass(slots=/kw_only=) needs 3.10")
    return out


def tracked(root):
    r = subprocess.run(["git", "-C", root, "ls-files", "*.py"], capture_output=True, text=True)
    files = r.stdout.split() if r.returncode == 0 else [os.path.relpath(os.path.join(d, f), root) for d, _, fs in os.walk(root) for f in fs if f.endswith(".py")]
    return [f for f in files if not f.startswith(EXCLUDE) and os.path.isfile(os.path.join(root, f))]


def self_test():
    bad = {
        "match": "match x:\n    case 1:\n        pass\n",
        "annotation": "def f(a: int | None) -> str | None:\n    return None\n",
        "classvar": "class A:\n    x: int | None = None\n",
        "isinstance": "isinstance(1, int | str)\n",
        "zip": "list(zip([1], [2], strict=True))\n",
        "dataclass": "from dataclasses import dataclass\n@dataclass(slots=True)\nclass B:\n    a: int\n",
    }
    good = {
        "lazy": "from __future__ import annotations\ndef f(a: int | None) -> str | None:\n    return None\n",
        "local-annotation": "def f():\n    x: int | None = None\n    return x\n",
        "optional": "from typing import Optional\ndef f(a: Optional[int]) -> None:\n    pass\n",
        "tuple": "isinstance(1, (int, str))\n",
    }
    fails = [f"{k}: not caught" for k, s in bad.items() if not check_source(s, k)] + [f"{k}: false alarm {check_source(s, k)}" for k, s in good.items() if check_source(s, k)]
    print("\n".join(fails) or f"check_py39 self-test ok ({len(bad)} bad, {len(good)} good)")
    return 1 if fails else 0


def main(argv):
    if "--self-test" in argv:
        return self_test()
    root = next((a for a in argv if not a.startswith("-")), os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    problems = []
    files = tracked(root)
    for f in files:
        with open(os.path.join(root, f), encoding="utf-8", errors="replace") as fh:
            problems += check_source(fh.read(), f)
    if problems:
        print("Python 3.9 compatibility (VFX CY2026/CY2027 + Rocky 9 run these tools):\n  " + "\n  ".join(problems))
        return 1
    print(f"check_py39: {len(files)} files ok on the 3.9 grammar and annotation rules")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
