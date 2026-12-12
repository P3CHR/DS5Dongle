"""Host regression: python tests/test_core.py (requires g++ on PATH)."""
import importlib.util
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('config_tool', ROOT / 'tools/config_tool.py')
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)


class CoreTests(unittest.TestCase):
    def test_firmware(self):
        # Both headers are free of platform includes, so the real code is compiled.
        with tempfile.TemporaryDirectory() as directory:
            for test in ('tx_queue_test.cpp', 'feature_cache_test.cpp'):
                exe = Path(directory) / (test + '.exe')
                subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                                '-I', str(ROOT / 'src'), str(ROOT / 'tests' / test),
                                '-o', str(exe)], check=True)
                subprocess.run([str(exe)], check=True)

    def test_telemetry_layout(self):
        # src/telemetry.h: 2 x u8, 6 x u16, 5 x u32, packed (static_assert there).
        self.assertEqual(struct.calcsize(tool.TELEMETRY_FMT), 34)
        self.assertEqual(len(tool.TELEMETRY_FIELDS),
                         len(struct.unpack(tool.TELEMETRY_FMT, bytes(34))))
        raw = bytes([0xC4, 0x83]) + struct.pack(
            tool.TELEMETRY_FMT, 1, 0b0011, 0, 900, 12, 250, 250, 47, 1, 2, 3, 4, 3600)
        stats = tool.parse_stats(raw + bytes(27))
        self.assertEqual(stats['rssi'], -60)
        self.assertEqual(stats['loop_max_us'], 900)
        self.assertEqual(stats['uptime_s'], 3600)
        self.assertEqual(stats['tx_audio_drops'], 2)
        self.assertTrue(stats['central'])
        self.assertFalse(stats['sniff'])
        # Firmware without telemetry answers with the two legacy bytes only.
        self.assertIsNone(tool.parse_stats(bytes([0xC4, 0x83]) + bytes(61)).get('version'))

    def test_config_layout(self):
        # src/config.h Config_body: version, float, 30 x u8 (static_assert there).
        self.assertEqual(tool.BODY_SIZE, 35)
        self.assertEqual(tool.FIELD_NAMES[-4:], ['bt_central', 'bt_flush_ms', 'speaker_idle_gate',
                                                 'haptics_symmetric'])


if __name__ == '__main__':
    unittest.main()
