"""Extract English pursuit lines with the USA GameCube speech selectors."""
import argparse
import hashlib
import struct
import subprocess
import tempfile
from pathlib import Path

import unicorn as uc
from unicorn import ppc_const as reg
from build_game_audio import encode
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256

# P2temp event IDs and number of neutral-selector variants in this revision.
EVENTS = {61: 10, 79: 4, 80: 4, 95: 9, 96: 32, 105: 7, 106: 7, 107: 6, 108: 6, 152: 4}
HASHES = {
    'evt': 'a90ac15b8c202b98b3729f83290aa177a2b51925d3b1ed29bde38e2bab77bf12',
    'idx': '332486766846e30d4989a60b85b7d8c388f8f230fa7cfcdbd1f37f4e60888ace',
    'big': 'dc501520ca84e996d609083e6a08ceedc60f574631fcda41aac4e19c7990035d',
}


def checked(path, expected):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f'Unexpected USA source {path}')
    return data


def clips(dol, source):
    raw = checked(dol, DOL_SHA256)
    evt, idx, big = (checked(source / f'copspeech_en.{ext}', digest)
                     for ext, digest in HASHES.items())
    cpu = uc.Uc(uc.UC_ARCH_PPC, uc.UC_MODE_32 | uc.UC_MODE_BIG_ENDIAN)
    cpu.mem_map(0x80000000, 0x1800000)
    for section in DolImage(raw).sections:
        cpu.mem_write(section.address, raw[section.offset:section.offset + section.size])
    scratch, bank, result, table, stop = 0x60002000, 0x60003000, 0x60004000, 0x61000000, 0x70000000
    cpu.mem_map(0x60000000, 0x10000)
    cpu.mem_map(stop, 0x10000)
    cpu.mem_map(table, 0x100000)
    cpu.mem_write(table, evt)
    cpu.reg_write(reg.UC_PPC_REG_MSR, 0x2000)

    def call(pc, *args):
        cpu.reg_write(reg.UC_PPC_REG_1, stop + 0x8000)
        for i, arg in enumerate(args):
            cpu.reg_write(reg.UC_PPC_REG_3 + i, arg)
        cpu.reg_write(reg.UC_PPC_REG_LR, stop)
        cpu.emu_start(pc, stop, count=3000)
        if cpu.reg_read(reg.UC_PPC_REG_PC) != stop:
            raise ValueError('Speech selector exceeded instruction budget')
        return cpu.reg_read(reg.UC_PPC_REG_3)

    banks = {}
    for i in range(struct.unpack_from('>I', idx, 84)[0]):
        _, size, off, audio = struct.unpack_from('>4I', idx, 88 + i * 16)
        banks[idx[off:off+2]] = (idx[off:off+size], audio)
    for event, count in EVENTS.items():
        e = call(0x8037d9a4, table, event) - table
        sentence = e + 4 * struct.unpack_from('>H', evt, e + 12)[0]
        phrase = sentence + 4 * evt[sentence + 8]
        if evt[e+6] != 1 or evt[sentence+2] >> 2 != 1:
            raise ValueError('Expected single phrase')
        data, base = banks[evt[phrase:phrase+2]]
        cpu.mem_write(scratch, struct.pack('>III', event, 0, 1))
        cpu.mem_write(bank, data)
        variant = 0
        for j in range(data[5]):
            entry = bank + 14 + j * ((data[4] & 127) + 2)
            if not call(0x8037ebb0, table + sentence, table + phrase, scratch, entry):
                continue
            if call(0x80381420, bank, j, result, result + 4) != 1:
                raise ValueError('Invalid sample index')
            offset, length = struct.unpack('>II', cpu.mem_read(result, 8))
            sample = big[base + offset:base + offset + length]
            if len(sample) != length or not sample.startswith(b'SCHl'):
                raise ValueError('Invalid speech segment')
            yield f'{event}_{variant}.nag', sample
            variant += 1
        if variant != count:
            raise ValueError(f'Unexpected variant count for {event}')


def build(dol, source, decoder, output):
    with tempfile.TemporaryDirectory() as tmp:
        stream, wav = Path(tmp)/'radio.asf', Path(tmp)/'radio.wav'
        for name, sample in clips(dol, source):
            stream.write_bytes(sample)
            subprocess.run([decoder, '-i', '-o', wav, stream], check=True, stdout=subprocess.DEVNULL)
            encode(wav, output/name, hashlib.sha256(sample).hexdigest())
            wav.unlink()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('dol', 'source', 'decoder', 'output'):
        parser.add_argument(key, type=Path)
    build(**vars(parser.parse_args()))
