# SPDX-License-Identifier: GPL-3.0-only
"""Allocate versions inside the serialized master workflow."""
import re
import subprocess


def next_version(tags):
    versions = [tuple(map(int, tag[1:].split("."))) for tag in tags
                if re.fullmatch(r"v\d{1,2}\.\d{1,2}\.\d{1,2}", tag)]
    if not versions:
        return "1.0.0"
    major, minor, patch = max(versions)
    carry, patch = divmod(patch + 1, 100)
    carry, minor = divmod(minor + carry, 100)
    if major + carry > 99:
        raise ValueError("fm1-base version space exhausted")
    return f"{major + carry}.{minor}.{patch}"


if __name__ == "__main__":
    def tags(*args):
        return subprocess.check_output(["git", "tag", *args], text=True).splitlines()

    existing = [t for t in tags("--points-at", "HEAD") if re.fullmatch(r"v\d+\.\d+\.\d+", t)]
    print(existing[0][1:] if existing else next_version(tags()))
