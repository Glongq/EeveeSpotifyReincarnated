"""Check the jailbreak code-shape finders against the IPA patchers on real Spotify executables.

For each executable the C finders (jailbreak/CodeShapePatches.h, compiled for the host) and the Python patchers
used by `build_eevee_9192.py --generic` apply the same four patches in the same order; the two results must be
byte-identical and agree on which patches were found. Spotify executables are supplied, never committed:

    python3 NativeDownloads/tools/test_jailbreak_shapes.py /path/to/Spotify [...]
"""
import subprocess
import sys
import tempfile
from pathlib import Path

from build_jailbreak import write_generated
from pixie_target import ROOT
from patch_offline_access_default import patch as access_default
from patch_offline_backup_default import patch as backup_default
from patch_key_request_mode import patch as key_mode
from patch_native_restrictions import patch as guard

PYTHON_ORDER = (("offline_access_default", access_default), ("offline_backup_default", backup_default),
                ("key_request_mode", key_mode), ("restriction_guard", guard))


def python_patches(data):
    applied = {}
    for name, patch in PYTHON_ORDER:
        data, report = patch(data)
        applied[name] = bool(report.get("applied"))
    return data, applied


def main(executables):
    if not executables:
        sys.exit(__doc__)
    failures = 0
    with tempfile.TemporaryDirectory(prefix="pixie-jb-shapes-") as temporary:
        work = Path(temporary)
        write_generated(work)
        harness = work / "harness"
        subprocess.run(["xcrun", "clang", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-I", str(ROOT / "jailbreak"), "-I", str(ROOT / "src" / "Spotify"),
                        "-I", str(ROOT / "src" / "Generated"), "-I", str(work),
                        str(ROOT / "tests" / "jailbreak_code_shapes.c"), "-o", str(harness)], check=True)
        for executable in map(Path, executables):
            output = work / "patched"
            run = subprocess.run([str(harness), str(executable), str(output)], capture_output=True, text=True)
            if run.returncode:
                print(f"FAIL {executable}: harness {run.returncode} {run.stdout}{run.stderr}")
                failures += 1
                continue
            c_applied = {line.split()[0]: "applied=1" in line for line in run.stdout.splitlines()}
            expected, py_applied = python_patches(executable.read_bytes())
            same = output.read_bytes() == expected and c_applied == py_applied
            failures += not same
            print(("ok  " if same else "FAIL") + f" {executable}")
            for line in run.stdout.splitlines():
                name = line.split()[0]
                print(f"     {line}" + ("" if c_applied[name] == py_applied.get(name) else f"   python applied={py_applied.get(name)}"))
            if output.read_bytes() != expected:
                print("     executables differ")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main(sys.argv[1:])
