#!/usr/bin/env python3
"""Guard the SDK 1.7.1 unit>0 null-dereference found on real hardware.

This source check complements GPU smoke tests: Azahar can tolerate reads near
zero that a physical 3DS faults on. It detects literal null binds, not arbitrary
invalid runtime pointers. Unit zero explicitly supports NULL in this SDK.
"""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
CALL = re.compile(r"C3D_TexBind\s*\(\s*([12])\s*,\s*(?:NULL|0|\(void\s*\*\)\s*0)\s*\)")

class TextureBindContract(unittest.TestCase):
    def test_no_null_on_secondary_texture_units(self):
        violations = []
        for directory in ("source_rockport", "source_bmw", "tools"):
            for path in (ROOT / directory).rglob("*.c"):
                code = path.read_text()
                for match in CALL.finditer(code):
                    line = code.count("\n", 0, match.start()) + 1
                    violations.append(f"{path.relative_to(ROOT)}:{line}: {match.group()}")
        self.assertEqual(violations, [], "Citro3D dereferences texture before binding unit 1/2:\n" + "\n".join(violations))

if __name__ == "__main__":
    unittest.main()
