#!/usr/bin/env python3
"""Verify playback of the approved startup clip against the independent encoder."""
import importlib.util
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("mknormtekvoice", root/"tools/mknormtekvoice.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
subprocess.run([sys.executable, str(root/"tools/mknormtekvoice.py"), "--check"], check=True)
samples, _ = m.read_samples(root/"assets/normtek/voice/startup.wav")
expected = struct.pack(f"<{len(samples)}h", *m.decode(m.encode(samples), len(samples)))
with tempfile.TemporaryDirectory() as td:
    td = Path(td)
    binary = td/"normvoice_test"
    subprocess.run(["gcc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Isrc",
                    "src/app/normvoice.c", "tests/normvoice_host.c", "-o", str(binary)],
                   cwd=root, check=True)
    outputs = (td/"normal.pcm", td/"partial.pcm")
    subprocess.run([str(binary), *(str(p) for p in outputs)], check=True)
    for out in outputs:
        assert out.read_bytes() == expected, f"sample mismatch: {out.name}"
print(f"Decoded {len(samples)} samples exactly match the reference, including partial queue writes.")
