#!/usr/bin/env python3
"""Compare original opening NoPostRaceScreen dispatch with explicit boundaries.

Runs the unchanged Game_EnterPostRaceFlow and attribute-getter functions.
External race finalization, UI, message queue and profile queries are captured
interfaces; this is not execution of the complete frontend state machine.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
from build_opening_career import GAMEPLAY_SHA256


def verify(a):
    from unicorn import Uc, UC_ARCH_PPC, UC_MODE_32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE
    from unicorn import ppc_const as r
    raw = a.dol.read_bytes()
    gameplay = a.gameplay.read_bytes()
    if hashlib.sha256(raw).hexdigest() != DOL_SHA256:
        raise ValueError('Unexpected original executable')
    if hashlib.sha256(gameplay).hexdigest() != GAMEPLAY_SHA256:
        raise ValueError('Unexpected original gameplay')
    evidence = json.loads(a.evidence.read_text())
    image = DolImage(raw)
    if image.c_string(0x803e08e4) != 'MFlowReadyForOutro':
        raise ValueError('Original outro-ready message kind differs')
    cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
    cpu.mem_map(0x80000000, 0x600000)
    cpu.mem_map(0x60000000, 0x10000)
    cpu.mem_map(0x70000000, 0x10000)
    for section in image.sections:
        cpu.mem_write(section.address, raw[section.offset:section.offset + section.size])
    cpu.reg_write(r.UC_PPC_REG_MSR, 0x2000)
    calls = []
    event_key = 0

    def hook(u, pc, size, context):
        if pc == 0x6000fff0:
            u.emu_stop()
            return
        if pc in (0x801a1e94, 0x801c4c80, 0x8019eac8, 0x801bc634):
            pass  # Explicit external finalization/owner/attribute-sync boundary.
        elif pc == 0x80057250:
            if u.reg_read(r.UC_PPC_REG_4) != 0x40f9929f or u.reg_read(r.UC_PPC_REG_5):
                raise ValueError('Original NoPostRaceScreen lookup differs')
            u.reg_write(r.UC_PPC_REG_3, 0x60008000)
        elif pc == 0x8014111c:
            # Message-kind constructor is an external captured interface. The
            # original literal identity above is checked, never relabelled.
            u.mem_write(u.reg_read(r.UC_PPC_REG_3), struct.pack('>I', 0x12345678))
        elif pc == 0x8020bf34:
            calls.append('MFlowReadyForOutro')
        elif pc == 0x801a7710:
            u.reg_write(r.UC_PPC_REG_3, event_key)
        elif pc == 0x801a4b4c:
            if u.reg_read(r.UC_PPC_REG_4) != event_key:
                raise ValueError('Original completion event identity differs')
            u.reg_write(r.UC_PPC_REG_3, 0x60009000)
        elif pc == 0x801c6980:
            calls.append('FE_ShowWinningPostRaceScreen')
        elif 0x801c4d98 <= pc < 0x801c4e80 or 0x801a5af4 <= pc < 0x801a5b48:
            return
        else:
            raise ValueError('Original postrace execution escaped: %08x' % pc)
        u.reg_write(r.UC_PPC_REG_PC, u.reg_read(r.UC_PPC_REG_LR))

    cpu.hook_add(UC_HOOK_CODE, hook)
    rows = []
    for stage in evidence['stages']:
        field = stage['source_fields'][str(0x40f9929f)]
        original = bytes.fromhex(field['original_bytes'])
        offset = field['file_offset']
        if (field['source_sha256'] != GAMEPLAY_SHA256 or
                gameplay[offset:offset+len(original)] != original or
                original != struct.pack('>I', int(field['value']))):
            raise ValueError('Original NoPostRaceScreen provenance differs')
        event_key = int(stage['event'], 16)
        for mode in (1, 2):
            for present in (False, True):
                calls.clear()
                cpu.mem_write(0x60000000, bytes(0xa000))
                cpu.mem_write(0x8041d30c, struct.pack('>I', 0x60001000))
                cpu.mem_write(0x8041d318, struct.pack('>I', 0x60006000))
                cpu.mem_write(0x60002aa8, struct.pack('>2I', mode, 0x60005000 if present else 0))
                cpu.mem_write(0x60005004, struct.pack('>I', 0x60007000))
                cpu.mem_write(0x60008000, original)
                cpu.reg_write(r.UC_PPC_REG_1, 0x7000ff00)
                cpu.reg_write(r.UC_PPC_REG_LR, 0x6000fff0)
                cpu.emu_start(0x801c4d98, 0x6000fff0, count=2000, timeout=100000)
                if cpu.reg_read(r.UC_PPC_REG_PC) != 0x6000fff0:
                    raise ValueError('Original postrace execution budget exceeded')
                immediate = mode == 2 and present and field['value']
                expected = ['MFlowReadyForOutro' if immediate else 'FE_ShowWinningPostRaceScreen']
                if calls != expected:
                    raise ValueError(('Original postrace dispatch differs', stage['event'], calls))
                completed = struct.unpack('>I', bytes(cpu.mem_read(0x60009004, 4)))[0]
                if completed != (2 if immediate else 0):
                    raise ValueError('Original immediate completion bit differs')
                rows.append(dict(event=stage['event'], mode=mode, event_present=present,
                                 no_postrace_screen=field['value'], calls=list(calls)))
    report = dict(schema=1, source_sha256=dict(dol=DOL_SHA256, gameplay=GAMEPLAY_SHA256),
                  original_cases=len(rows), cases=rows,
                  limits=['External finalization, owner, message-kind/queue and UI calls are captured boundaries',
                          'This verifies dispatch, not full original frontend dismissal/restart lifecycle'])
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(dict(original_cases=len(rows), mismatches=0)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('dol', 'gameplay', 'evidence', 'output'):
        parser.add_argument('--'+name, type=Path, required=True)
    verify(parser.parse_args())
