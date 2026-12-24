"""Shared by the F6 checks: F4's helpers, the new line's format, and what the spec says the RAM part must be."""
import re, sys
from fractions import Fraction
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "f4-game-close-detection"))
from common import *
LINE = re.compile(r"(\d\d:\d\d:\d\d)  CPU (?:((?:\d|[1-9]\d|100)\.\d)%|not available)  RAM (?:((?:\d|[1-9]\d|100)\.\d)% \(((?:0|[1-9]\d*)\.\d) GB\)|not available)")
GB = 1024 ** 3

def right(shown, exact):
    """Rounded to 1 decimal. On an exact tie, either neighbour is fine."""
    return abs(Fraction(shown) - exact) <= Fraction(1, 20) + Fraction(1, 10 ** 9)

def ram_ok(m, usable, available):
    """Whether the RAM part of this line follows S2 and E5 for a reading, or None for a failed one."""
    if usable is None or usable == 0 or available > usable: return m[3] is None and m[4] is None
    used = usable - available
    return m[3] is not None and right(m[3], Fraction(100 * used, usable)) and right(m[4], Fraction(used, GB))
