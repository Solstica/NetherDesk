import json
import tempfile
import unittest
from pathlib import Path
from summarize_input_log import summarize, read_log, MAX_BYTES

class InputLogTest(unittest.TestCase):
    def test_zero_and_unknown(self):
        self.assertEqual(summarize([])["status"], "no_matching_records")
        self.assertIsNone(summarize(["private app title not a record"])["first_input_result"])
    def test_redaction(self):
        secret = "DO-NOT-EXPORT-PRIVATE"
        r = summarize([
            f"{secret} Windows input: kind=pointer, reason=higher_integrity, selected=service, final=service, service_available=false, outcome=failed",
            f"{secret} Remote input result: queue_ms=13 execution_ms=0 result=failed",
            f"{secret} Remote input result: queue_ms=0 execution_ms=2 result=applied",
            f"{secret} Service mouse button release failed: button=0, response={{\"ok\":false,\"error\":\"service_input_denied\",\"secret\":\"{secret}\"}}",
            f"{secret} SendInput failed for key_code=77, is_down=true, err=31",
            f"{secret} SendInput failed for mouse x=231, y=451, wheel=0, flag=1, err=31",
            f"{secret} User desktop input unavailable: session_id=987654,error=31",
            f"{secret} Remote input queue overflow: clearing stale input and releasing keys/buttons",
            f"{secret} Releasing 3 remote keyboard keys, reason=fixture",
            f"{secret} arbitrary unrelated text"
        ])
        self.assertEqual(r["higher_integrity_fail"],1)
        self.assertEqual(r["service_failed"],1)
        self.assertEqual(r["input_failed"],1)
        self.assertEqual(r["service_release_denied"],1)
        self.assertEqual(r["native_key_fail"],1)
        self.assertEqual(r["native_mouse_fail"],1)
        self.assertEqual(r["desktop_unavailable"],1)
        self.assertEqual(r["queue_overflow"],1)
        self.assertEqual(r["key_cleanup"],1)
        self.assertEqual(r["max_queue_ms"],13)
        self.assertEqual(r["max_execute_ms"],2)
        self.assertEqual(r["first_input_result"],"failed")
        self.assertEqual(r["last_input_result"],"applied")
        self.assertNotIn(secret,json.dumps(r))
        for value in ("987654","key_code","231","451","response"):
            self.assertNotIn(value,json.dumps(r))
    def test_missing_and_tail(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"file"
            self.assertEqual(read_log(p),{"status":"log_missing"})
            p.write_bytes(b"unrelated\n"+b"x"*MAX_BYTES+b"\nRemote input result: queue_ms=3 execution_ms=1 result=failed\n")
            r=read_log(p)
            self.assertTrue(r["tail_truncated"])
            self.assertEqual(r["input_failed"],1)
            self.assertEqual(r["max_queue_ms"],3)
if __name__=="__main__":
    unittest.main()
