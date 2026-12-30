#!/usr/bin/env python
"""Hold recomplauncher.json to RecompLauncher's own schema.

    python tools/recomplauncher_check.py [--file recomplauncher.json] [--schema PATH]

RecompLauncher reads the file at the top of each release
(docs/recomplauncher.md). Its schema, the one the file's $schema address
serves, is RecompLauncher's docs/recomplauncher.schema.json
(docs/recomplauncher-round.md "L0-m (schema) as run": the address and the
file at the commit below have the same SHA-256). That file is in a GPL-3.0
repository with no licence of its own, so it is NEVER copied into this tree
(docs/LICENSING.md 4): this tool holds a URL, a commit and a hash only.

What it does:

1. Gets the schema: from raw.githubusercontent.com at SCHEMA_COMMIT, or from
   --schema PATH (offline: a copy you fetched yourself, kept outside the
   tree). It refuses the bytes unless their SHA-256 is SCHEMA_SHA256, so a
   pinned run goes red only for a change of ours, or when GitHub cannot be
   reached (exit 2, with a sentence).
2. Validates the file as JSON Schema draft 7 with the `jsonschema` package
   (CI pins it: pip install jsonschema==4.25.0). The schema itself passes
   check_schema first.
3. Plants an unknown top-level key in a copy of the file and expects the
   schema to refuse it: a schema that refuses nothing would pass every file,
   and this run would say nothing.
4. Checks what the schema does not: each `saves` path has its `*` in the
   last part only, and no `?` or `[`. RecompLauncher matches `*` alone
   (`wild` in its src-tauri/src/saves.rs, read at SCHEMA_COMMIT); a `?` is
   taken as the letter, so `BISLPS0?.DAT` would back up nothing.

To move the pin: fetch the new file, read what changed, then change
SCHEMA_COMMIT and SCHEMA_SHA256 together (and say so in
docs/recomplauncher-round.md).

Exit codes: 0 the file passes; 1 the file fails (each error printed);
2 the schema could not be got or is not the pinned one, or jsonschema is
missing.
"""
import argparse
import copy
import hashlib
import json
import os
import sys
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SCHEMA_REPO = "elripalda/RecompLauncher"
SCHEMA_COMMIT = "a94be9012be0e12dc07d23a022f81af5af55413c"   # the tag v0.95.0-beta.3, 2026-12-27: the first with start.opens
SCHEMA_PATH = "docs/recomplauncher.schema.json"
SCHEMA_SHA256 = "86898398101fd92e2379006f10064bf5eb741dd3f166851c3019aa835ef5b614"
SCHEMA_URL = "https://raw.githubusercontent.com/%s/%s/%s" % (SCHEMA_REPO, SCHEMA_COMMIT, SCHEMA_PATH)

PLANTED_KEY = "recomplauncher_check_planted_key"


def fail(code, msg):
    print("recomplauncher_check: " + msg, file=sys.stderr)
    sys.exit(code)


def get_schema(path):
    if path:
        try:
            with open(path, "rb") as f:
                raw = f.read()
        except OSError as e:
            fail(2, "cannot read the schema file %s: %s" % (path, e.strerror or e))
        where = path
    else:
        req = urllib.request.Request(SCHEMA_URL, headers={"User-Agent": "recomplauncher-check"})
        try:
            with urllib.request.urlopen(req, timeout=30) as r:
                raw = r.read()
        except (urllib.error.URLError, OSError) as e:
            fail(2, "cannot download the schema from %s (%s). Check the network, or give a copy "
                    "with --schema PATH." % (SCHEMA_URL, getattr(e, "reason", e)))
        where = SCHEMA_URL
    digest = hashlib.sha256(raw).hexdigest()
    if digest != SCHEMA_SHA256:
        if hashlib.sha256(raw.replace(b"\r\n", b"\n")).hexdigest() == SCHEMA_SHA256:
            fail(2, "the schema file %s is the pinned one with Windows line ends (CRLF), as a git "
                    "checkout with core.autocrlf makes it. Use the raw file: git show %s:%s, or "
                    "the download." % (where, SCHEMA_COMMIT[:8], SCHEMA_PATH))
        fail(2, "the schema from %s has SHA-256 %s, not the pinned %s (commit %s). It is another "
                "file: do not use it. To move the pin, see this tool's header."
             % (where, digest, SCHEMA_SHA256, SCHEMA_COMMIT[:8]))
    try:
        return json.loads(raw.decode("utf-8")), where
    except (UnicodeDecodeError, json.JSONDecodeError) as e:
        fail(2, "the pinned schema does not parse: %s" % e)


def where_of(err):
    return "/".join(str(p) for p in err.absolute_path) or "(top)"


def saves_errors(doc):
    out = []
    for i, p in enumerate(doc.get("saves", []) if isinstance(doc.get("saves"), list) else []):
        if not isinstance(p, str):
            continue
        parts = p.replace("\\", "/").split("/")
        if any(c in p for c in "?["):
            out.append("saves/%d: %r has ? or [, which RecompLauncher takes as a letter; "
                       "only * is a wildcard" % (i, p))
        if any("*" in part for part in parts[:-1]):
            out.append("saves/%d: %r has * before its last part; RecompLauncher matches * "
                       "in the last part only" % (i, p))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--file", default=os.path.join(ROOT, "recomplauncher.json"),
                    help="the file to check (default: recomplauncher.json at the repository's root)")
    ap.add_argument("--schema", metavar="PATH",
                    help="a copy of the pinned schema on disk, in place of the download (it must have "
                         "the pinned SHA-256)")
    a = ap.parse_args()

    try:
        import jsonschema
        from importlib.metadata import version
    except ImportError:
        fail(2, "the jsonschema package is missing: pip install jsonschema==4.25.0")

    schema, where = get_schema(a.schema)
    try:
        with open(a.file, encoding="utf-8") as f:
            doc = json.load(f)
    except OSError as e:
        fail(1, "cannot read %s: %s" % (a.file, e.strerror or e))
    except json.JSONDecodeError as e:
        fail(1, "%s is not JSON: %s" % (a.file, e))

    v = jsonschema.Draft7Validator
    try:
        v.check_schema(schema)
    except jsonschema.exceptions.SchemaError as e:
        fail(2, "the pinned schema is not a valid draft 7 schema: %s" % e.message)
    validator = v(schema)

    errors = sorted(validator.iter_errors(doc), key=lambda e: list(e.absolute_path))
    problems = ["%s: %s" % (where_of(e), e.message) for e in errors] + saves_errors(doc)

    planted = copy.deepcopy(doc)
    if isinstance(planted, dict):
        planted[PLANTED_KEY] = True
    if validator.is_valid(planted):
        fail(2, "the schema took a planted unknown key: it would pass any file, so this check "
                "proves nothing. Read the schema before you trust it.")

    print("schema: %s (sha256 %s..., jsonschema %s, draft 7)" % (where, SCHEMA_SHA256[:12], version("jsonschema")))
    print("a planted unknown key is refused: yes")
    if problems:
        print("%s: %d problem(s)" % (os.path.relpath(a.file, ROOT) if a.file.startswith(ROOT) else a.file,
                                     len(problems)))
        for p in problems:
            print("  " + p)
        return 1
    print("%s: valid" % (os.path.relpath(a.file, ROOT) if a.file.startswith(ROOT) else a.file))
    return 0


if __name__ == "__main__":
    sys.exit(main())
