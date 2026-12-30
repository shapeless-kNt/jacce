import runpy
import unittest
from pathlib import Path

tool = runpy.run_path(str(Path(__file__).resolve().parents[1]/"scripts/jacce-check.py"))
report=b"JACCE5 STATUS 1 60123 81000 44000 5123456 4000000 312345 252122 0 16383 16191 1 1 1 1 1 15\r\n"


class Wire:
    def __init__(self,*answers):
        self.sent=[]
        self.answers=iter(answers)

    def write(self,data):
        self.sent.append(data)
        return len(data)

    def read_until(self,term,size):
        assert term==b"\n" and size>0
        return next(self.answers)


class ProbeTest(unittest.TestCase):
    def test_partial(self):
        wire=Wire(b"other traffic\n",b"JACCE7 READY\n",report[:25],report[25:])
        status=tool["read"](wire)
        self.assertEqual(status["available"],tool["FLAGS"])
        self.assertNotIn("gsm",status["observed"])
        self.assertEqual(status["radio_build"],15)
        self.assertEqual(wire.sent,[b"JACCE5 STATUS\n"])

    def test_invalid(self):
        for line in (report[:-8],report.replace(b" 81000 ",b" 4000 "),
                     report.replace(b" 60123 ",b" 4294967296 "),report.replace(b" 1 ",b" 2 "),
                     b"JACCE5 RSS 32\n",report+b" extra"):
            self.assertIsNone(tool["decode"](line,False))

    def test_sample(self):
        for count in (-3,-2,-1,0,32):
            wire=Wire(report,b"JACCE5 RSS 31\n",b"JACCE5 RSS %d\n"%count)
            self.assertEqual(tool["read"](wire,True),count)
            self.assertEqual(wire.sent,[b"JACCE5 RSS\n"])


if __name__=="__main__":
    unittest.main()
