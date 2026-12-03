"""Puts tools/bench/phase3 on the import path of its tests and names the repository root."""
import os
import sys

PACKAGE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(PACKAGE)))
REPORT = os.path.join(ROOT, "plan", "wave5", "phase3-measure.md")
if PACKAGE not in sys.path:
    sys.path.insert(0, PACKAGE)
