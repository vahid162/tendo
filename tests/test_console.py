from contextlib import redirect_stdout
from io import BytesIO, StringIO
from pathlib import Path
import runpy
import ssl
import unittest
from unittest.mock import Mock


console = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts" / "tando_console.py"))


class ConsoleTests(unittest.TestCase):
    def exercise(self, command, answers=b"TANDO END\n", payload=b""):
        sock = Mock()
        self.sent = sock.sendall
        with redirect_stdout(StringIO()):
            console["execute"](sock, BytesIO(answers), command, payload)

    def test_normal_commands_are_framed_individually(self):
        for command in "p12sulweghrbitn?":
            self.exercise(command)
            self.sent.assert_called_once_with(command.encode() + b"\n")

    def test_passive_session_sends_no_demo_command(self):
        self.exercise("watch")
        self.sent.assert_not_called()

    def test_reject_raw_reset_or_concatenated_commands(self):
        for command in ("D", "CONFIRM RESET", "ii", "p\nD", "@"):
            with self.assertRaises(ValueError):
                self.exercise(command)
            self.sent.assert_not_called()

    def test_reset_requires_device_acknowledgement(self):
        with self.assertRaises(RuntimeError):
            self.exercise("reset-progress")
        self.sent.assert_called_once_with(b"D\n")
        self.exercise("reset-progress", b"RESET PENDING\nTANDO END\nRESET DONE\nTANDO END\n")
        self.assertEqual([x.args[0] for x in self.sent.call_args_list], [b"D\n", b"CONFIRM RESET\n"])

    def test_network_change_is_separate_from_confirmation(self):
        self.exercise("wifi", b"WIFI TRIAL 120s\nTANDO END\n", b"6162:6364")
        self.sent.assert_called_once_with(b"wifi 6162:6364\n")
        with self.assertRaises(RuntimeError):
            self.exercise("confirm-wifi", b"WIFI NOT SAVED\nTANDO END\n")
        with self.assertRaises(ValueError):
            self.exercise("wifi", payload=b"00:ff\nD")

    def test_missing_ack_does_not_repeat_an_action(self):
        with self.assertRaises(ConnectionError):
            self.exercise("reboot", b"")
        self.sent.assert_called_once_with(b"reboot\n")

    def test_timed_monitor_can_finish_quietly(self):
        stream = Mock()
        stream.readline.side_effect = TimeoutError
        console["follow"](Mock(), stream, 1)
        with self.assertRaises(TimeoutError):
            console["follow"](Mock(), stream, 0)

    @unittest.skipUnless(getattr(ssl, "HAS_PSK", False), "requires Python TLS-PSK")
    def test_only_psk_for_tls12(self):
        ctx = console["context"](b"test only")
        self.assertEqual(ctx.minimum_version, ssl.TLSVersion.TLSv1_2)
        self.assertEqual(ctx.maximum_version, ssl.TLSVersion.TLSv1_2)
        self.assertEqual([c["name"] for c in ctx.get_ciphers() if c["protocol"] != "TLSv1.3"],
                         ["PSK-AES128-GCM-SHA256"])
