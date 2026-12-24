import json, sys, tempfile, unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import forge_lod_family_scan as scan
import forge_lod_batch_compare as batch
import forge_lod_probe as probe

class ForgeLodFamilyScanTests(unittest.TestCase):
    def fixture(self, root):
        archive = root / "DataPC_ACE_Egypt.forge"; archive.write_bytes(b"fixture archive")
        names = [("BIO_Boulder_MED_Climb_03_LOD0",10),("BIO_Boulder_MED_Climb_03_LOD1",9),
                 ("BIO_Boulder_MED_Climb_03_LOD2",8),("BIO_Boulder_MED_Climb_03_LOD3",7),
                 ("EGY_RUI_Block_Stone_01A_LOD0",6),("EGY_RUI_Block_Stone_01A_LOD1",5),
                 ("EGY_RUI_Block_Stone_01A_LOD2",4),("EGY_RUI_Block_Stone_01A_LOD3",3),
                 ("EGY_RUI_Block_Stone_01A",2)]
        entries=[{"index":i,"name":n,"stored_size":z,"offset":0,"resource_id":i+1} for i,(n,z) in enumerate(names)]
        index=root/"index.json"
        index.write_text(json.dumps({"schema":probe.EXPECTED_SCHEMA,"source_file":archive.name,"version":28,"entries":entries}))
        return archive,index
    def test_discovers_complete_four_lod_families(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive,index=self.fixture(Path(tmp))
            families=scan.discover_families(scan.load_index(index,archive))
            self.assertEqual({f["family"] for f in families},{"BIO_Boulder_MED_Climb_03","EGY_RUI_Block_Stone_01A"})
            self.assertEqual(families[0]["lods"],[0,1,2,3])
    def test_prefix_filter(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive,index=self.fixture(Path(tmp))
            families=scan.discover_families(scan.load_index(index,archive),family_prefix="BIO_")
            self.assertEqual([f["family"] for f in families],["BIO_Boulder_MED_Climb_03"])
    def test_batch_compare_uses_discovered_families(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); archive=root/"DataPC_ACE_Egypt.forge"; marker=probe.CUSTOM_PREFIX
            names=[f"TEST_Mesh_LOD{i}" for i in range(4)]
            # Regression: an extra marker after the resource name must not be mistaken
            # for the name-header marker (the old second-marker rule failed here).
            payloads=[marker+b"HEAD"+n.replace("TEST_Mesh", "TESTMesh").encode()+b"\0POST"+marker+bytes([i]) for i,n in enumerate(names)]
            data=b"ARCHIVE!"; entries=[]
            for i,payload in enumerate(payloads):
                entries.append({"index":i,"name":names[i],"offset":len(data),"stored_size":len(payload),"resource_id":i+1}); data+=payload
            archive.write_bytes(data); index=root/"index.json"
            index.write_text(json.dumps({"schema":probe.EXPECTED_SCHEMA,"source_file":archive.name,"file_size":len(data),"version":28,"entries":entries}))
            report=batch.batch_compare(archive,index,8,max_families=3)
            self.assertEqual(report["selection"]["compared_family_count"],1)
            self.assertEqual(report["families"][0]["family"],"TEST_Mesh")
            self.assertEqual(len(report["families"][0]["resources"]),4)

if __name__ == "__main__": unittest.main()
