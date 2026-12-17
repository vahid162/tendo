"""Run the firmware state machines on the host without an attached board."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class FirmwareTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "host g++ unavailable")
    def test_interactions_and_recovery(self):
        root = Path(__file__).resolve().parents[1]
        host = root / "tests" / "host"
        sketch = root / "firmware" / "tando_final_demo_15min"
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "regression"
            subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", "-I", str(host),
                 "-I", str(sketch), str(host / "regression.cpp"), "-o", str(binary)],
                check=True,
            )
            subprocess.run([str(binary)], check=True, timeout=10)
