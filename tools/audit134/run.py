"""Compile the four regression suites and verify every case ran."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parent
groups = {"land": ("L", 14), "continuity": ("C", 7), "inventory": ("R", 11), "prompts": ("P", 13)}
for suite, (prefix, last) in groups.items():
    print(f"\n=== {suite} ===", flush=True)
    result = subprocess.run([sys.executable, "-B", str(root / (suite + ".py"))],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print(result.stdout, flush=True)
    result.check_returncode()
    observed = {int(i) for i in re.findall(r"^" + prefix + r"(\d+)", result.stdout, re.M)}
    missing = set(range(0 if prefix == "L" else 1, last + 1)) - observed
    if missing:
        raise SystemExit(f"{suite} did not report cases {sorted(missing)}")
print("All 46 numbered regression cases reported and assertions passed. Simulated inputs only.")
