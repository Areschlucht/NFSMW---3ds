"""Verify GameCube controller evidence from a private USA ATTRIBUTES.BIN."""
from pathlib import Path
import math
import struct
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from vehicle_attributes import VehicleAttributes, string, vlt_hash


def check(path):
    database = VehicleAttributes(path.read_bytes())
    # InputDefParser.cpp matches each ControllerDataRecord by device ID.
    # The first records here are pad inputs. W_* alternatives are wheel inputs.
    expected = {
        'drive_analog': {
            'GAMEACTION_GAS':'R', 'GAMEACTION_BRAKE':'L', 'GAMEACTION_HANDBRAKE':'A',
            'GAMEACTION_NOS':'B', 'GAMEACTION_RESET':'Z', 'GAMEACTION_STEERLEFT':'ALX_L',
            'GAMEACTION_STEERRIGHT':'ALX_R', 'CAMERAACTION_LOOKBACK':'ARY_D',
            'CAMERAACTION_CHANGE':'R3', 'GAMEACTION_GAMEBREAKER':'ARY_U',
            'GAMEACTION_SHIFTUP':'Y', 'GAMEACTION_SHIFTDOWN':'X',
        },
        'hud': {
            'HUDACTION_ENGAGE_EVENT':'DUp', 'HUDACTION_SKIPNIS':'A',
            'HUDACTION_PAUSEREQUEST':'Start', 'HUDACTION_PAD_DOWN':'DDown',
            'HUDACTION_PAD_LEFT':'DLeft', 'HUDACTION_PAD_RIGHT':'DRight',
        },
    }
    for preset, bindings in expected.items():
        row = database.find('controller', preset)
        for action, button in bindings.items():
            field = database.field_value(row, action)
            raw = bytes.fromhex(field['value']['values'][0]['raw_hex'])
            key, ptr, update, lower, upper = struct.unpack_from('>IIIff', raw, 8)
            assert string(database.bin, ptr) == button and vlt_hash(button) == key, action
            if button in ('ALX_L', 'ALX_R'):
                assert math.isclose(lower,.3,abs_tol=1e-6) and upper == 0
            print(preset, action, button, update, round(lower,4), round(upper,4))


if __name__ == '__main__':
    check(Path(sys.argv[1]))
