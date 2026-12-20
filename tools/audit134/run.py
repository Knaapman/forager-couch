"""Run all four observational suites. Compare the output with docs/AUDIT-1.3.4.md."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parent
groups = {"land": ("L", 6), "continuity": ("C", 7), "inventory": ("R", 11), "prompts": ("P", 13)}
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
print("All case IDs reported. Compare results with docs/AUDIT-1.3.4.md before judging behavior.")
