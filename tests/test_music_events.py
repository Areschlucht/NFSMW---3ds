"""Synthetic directory tests that run without the private music banks."""
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from music_metadata_inspect import event_records


class EventDirectory(unittest.TestCase):
    def setUp(self):
        data = self.data = bytearray(152)
        data[:6] = b'PFDx\x05\x01'
        data[15] = 2
        struct.pack_into('>3I', data, 0x1c, 72, 76, len(data))
        struct.pack_into('>HH', data, 72, 19, 27)
        data[88:92] = bytes.fromhex('6e728201')
        data[120:124] = bytes.fromhex('abcdef02')

    def test_records(self):
        self.assertEqual(event_records(self.data), [
            dict(key='6e7282', offset=76, actions=1),
            dict(key='abcdef', offset=108, actions=2)])

    def test_invalid_records(self):
        for index, value in [(75, 19), (75, 255), (123, 1), (15, 0)]:
            data = self.data.copy()
            data[index] = value
            with self.assertRaises(ValueError):
                event_records(data)
        with self.assertRaises(ValueError):
            event_records(self.data[:-1])


if __name__ == '__main__':
    unittest.main()
