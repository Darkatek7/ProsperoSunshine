# SPDX-License-Identifier: GPL-3.0-only
"""Make a PS5 Payload Manager source from the normal host in a stable release archive."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import tarfile


def build(directory, version, repository):
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("expected a stable release version")
    if not re.fullmatch(r"[A-Za-z0-9_-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("expected owner/repository")
    stem = f"prosperosunshine-{version}"
    filename = "prospero_sunshine.elf"
    with tarfile.open(directory / f"{stem}.tar.gz", "r:gz") as archive:
        member = archive.getmember(f"{stem}/{filename}")
        if not member.isfile():
            raise ValueError("expected a regular host file")
        host = archive.extractfile(member).read()
    if not host.startswith(b"\x7fELF"):
        raise ValueError("expected an ELF host")
    source = f"https://github.com/{repository}"
    payload = {
        "id": "prosperosunshine",
        "name": "ProsperoSunshine",
        "filename": filename,
        "url": f"{source}/releases/download/v{version}/{filename}",
        "version": f"v{version}",
        "checksum": hashlib.sha256(host).hexdigest(),
        "category": "Networking",
        "description": "Stream your PS5 to Moonlight. Host only. Use one autoload entry.",
        "source": source,
    }
    catalog = {"name": "ProsperoSunshine", "payloads": [payload]}
    (directory / filename).write_bytes(host)
    (directory / "payloads.json").write_text(json.dumps(catalog, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version")
    parser.add_argument("repository")
    parser.add_argument("--directory", type=Path, default=Path("dist"))
    args = parser.parse_args()
    build(args.directory, args.version, args.repository)
