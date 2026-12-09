#!/usr/bin/env python3
"""Write src/game/achievements/ranked_key.inc from BOF3X_RANKED_KEY.

The ranked saves' key (DIV-0255, docs/achievements-recomp.md 3b) is not in
the repository. The release workflow holds it as a secret and runs this
before each build; achievements.cpp includes the file when it is there. The
variable is hex, 32 to 128 digits (16 to 64 bytes). With the variable unset
or empty nothing is written, the build has no key, and every run is Casual:
that is how a fork or a development build is meant to be. The key is never
printed.
"""
import os
import re
import sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "src", "game", "achievements",
                   "ranked_key.inc")


def main() -> int:
    key = os.environ.get("BOF3X_RANKED_KEY", "").strip()
    if not key:
        print("::warning::BOF3X_RANKED_KEY is not set: this build has no ranked key, so it makes no ranked run")
        return 0
    if not re.fullmatch(r"[0-9A-Fa-f]+", key) or len(key) % 2 or not 32 <= len(key) <= 128:
        print("::error::BOF3X_RANKED_KEY must be 32 to 128 hex digits (an even count)")
        return 1
    data = bytes.fromhex(key)
    if len(set(data)) < 8:
        print("::error::BOF3X_RANKED_KEY has fewer than 8 different byte values: not a random key")
        return 1
    with open(OUT, "w", encoding="ascii", newline="\n") as f:
        f.write(", ".join("0x%02X" % b for b in data) + "\n")
    print("ranked key: %d bytes written to src/game/achievements/ranked_key.inc" % len(data))
    return 0


if __name__ == "__main__":
    sys.exit(main())
