# SPDX-License-Identifier: GPL-3.0-only
"""Check the downloadable host and the checksum a Payload Manager client receives."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile


script = Path(__file__).resolve().parents[1] / "scripts/payload_catalog.py"
with tempfile.TemporaryDirectory() as temporary:
    directory = Path(temporary)
    filename = "prospero_sunshine.elf"
    host = b"\x7fELF normal"
    for version in ("1.2.3", "1.2.3-debug"):
        stem = f"prosperosunshine-{version}"
        data = host if version == "1.2.3" else b"\x7fELF debug"
        with tarfile.open(directory / f"{stem}.tar.gz", "w:gz") as archive:
            member = tarfile.TarInfo(f"{stem}/{filename}")
            member.size = len(data)
            archive.addfile(member, io.BytesIO(data))
    command = [sys.executable, str(script), "--directory", temporary]
    subprocess.run(command + ["1.2.3", "owner/project"], check=True)
    rejected = subprocess.run(command + ["1.2.3-debug", "owner/project"], capture_output=True)
    assert rejected.returncode and b"stable release" in rejected.stderr
    item, = json.loads((directory / "payloads.json").read_text())["payloads"]
    assert item["id"] == "prosperosunshine" and item["version"] == "v1.2.3"
    assert item["url"] == f"https://github.com/owner/project/releases/download/v1.2.3/{filename}"
    assert (directory / item["filename"]).read_bytes() == host
    assert item["checksum"] == hashlib.sha256(host).hexdigest()
print("PASS payload catalog")
