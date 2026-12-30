import io
from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from bench import FIELDS,summarize
def parse(*rows):
    return summarize(io.StringIO(",".join(FIELDS)+"\n"+"\n".join(rows)))
class Bench(unittest.TestCase):
    def test_sparse_and_routes(self):
        got=parse("lan-ip,1920x1080,60,10,11,59,0,", "lan-ip,1920x1080,60,30,,,2,70",
                  "wan-turn,1920x1080,60,55,,,,", "unknown,1920x1080,60,22,,,,")
        g=got[("lan-ip","1920x1080",60)]
        self.assertEqual(g["rtt_ms"],(2,20,30));self.assertEqual(g["click_to_photon_ms"],(1,70,70))
        self.assertEqual(len(got),3)
    def test_percentile(self):
        g=parse(*["lan-ip,1280x720,30,%d,,,,"%i for i in range(1,21)])
        self.assertEqual(g[("lan-ip","1280x720",30)]["rtt_ms"],(20,10.5,19))
    def test_bad(self):
        for row in ["wan?,1920x1080,60,2,,,,", "lan-ip,1920x1080,60,,,,,", "lan-ip,1920x1080,60,nan,,,,",
                    "lan-ip,1920x1080,60,1,,,101,", "lan-ip,no,60,3,,,,", "lan-ip,1920x1080,60,0"]:
            with self.subTest(row=row),self.assertRaises(ValueError): parse(row)
if __name__=="__main__": unittest.main()
