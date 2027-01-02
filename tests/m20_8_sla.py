"""SLA1 validation, playback and event windows on one and four threads."""
import unittest
import m20_6_composite as base

HEADER = 'SLA1 100 1;bone 0 -1 0 0 0'


class Animation(unittest.TestCase):
    setUp = base.Composite.setUp
    run_op = base.Composite.run_op
    verify = base.Composite.verify

    def define(self, data=HEADER, valid=True):
        self.code.extend(['    let name:Text := "move.sla"', f'    let data:Text := "{data}"'])
        self.run_op('DefineAnimation [] [name data] []', valid, 'Bool')
        self.code.append('    run clip:I32 := (R.OpenAnimation [] [name] [])')
        self.run_op('AnimationInfo [clip 2] [] []', 1 if valid else -1)

    def test_windows(self):
        self.define(HEADER+';event 70 3;event 0 1;event 70 4')
        self.run_op('EventCount [clip -1 200] [] []', 7)
        for i, (eid, ms) in enumerate([(1,0),(3,70),(4,70),(1,100),(3,170),(4,170),(1,200)]):
            for field, value in enumerate((eid,ms)):
                self.run_op(f'EventInfo [clip -1 200 {i} {field}] [] []', value)
        self.run_op('EventCount [clip 70 100] [] []', 1)
        self.run_op('EventCount [clip 70 70] [] []', 0)
        self.run_op('EventCount [clip 70 69] [] []', -1)
        self.run_op('EventInfo [clip 70 100 1 0] [] []', -1)
        self.verify()

    def test_skip(self):
        self.define('SLA1 1 1;bone 0 -1 0 0 0;event 0 0;event 0 1')
        self.run_op('EventCount [clip -1 2147483647] [] []', 2147483647)
        self.run_op('EventInfo [clip 2147483646 2147483647 1 1] [] []', 2147483647)
        self.verify()

    def test_pose(self):
        self.define('SLA1 100 0;bone 0 -1 0 0 0;key 0 100 10 0 0;key 0 0 0 0 0;event 100 7')
        self.run_op('EventCount [clip -1 500] [] []', 1)
        for actor, time in [('first',50),('second',500)]:
            self.code.append(f'    run {actor}:I32 := (R.Composite [4 4] [] [])')
            self.run_op(f'ApplyAnimation [{actor} clip {time}] [] []', True, 'Bool')
        self.run_op('BonePoint [first 0 0 0 0] [] []', 5)
        self.run_op('BonePoint [second 0 0 0 0] [] []', 10)
        self.verify()

    def test_bind(self):
        self.define(HEADER+';bind 0 0 0 0;key 0 0 1 1 0')
        base.Composite.create(self)
        self.run_op('ApplyAnimation [actor clip 0] [] []', False, 'Bool')
        base.Composite.sprite(self,'red','SLS1 1 1;clear #ff0000ff')
        base.Composite.part(self,0,'red','0 0 0 1 1 0 0 0')
        self.run_op('ApplyAnimation [actor clip 0] [] []', True, 'Bool')
        base.Composite.pixel(self,1,1,0,255)
        self.verify()

    def test_cache(self):
        self.define()
        self.run_op('DefineAnimation [] [name data] []', False, 'Bool')
        self.code.extend(['    let alias:Text := "alias.sla"',
                          '    run before:I32 := (R.UsedBytes [] [] [])'])
        self.run_op('DefineAnimation [] [alias data] []', True, 'Bool')
        self.run_op('UsedBytes [] [] []','before')
        self.run_op('OpenAnimation [] [alias] []','clip')
        self.run_op('Release [clip] [] []', True, 'Bool')
        self.run_op('AnimationInfo [clip 0] [] []',100)
        self.run_op('Release [clip] [] []', True, 'Bool')
        self.run_op('AnimationInfo [clip 0] [] []',-1)
        self.verify()

    def test_quota(self):
        self.define(valid=False)
        self.run_op('UsedBytes [] [] []',0)
        self.verify(1024)

    def test_duplicate(self):
        self.define(HEADER+';key 0 0 1 2 3;key 0 0 3 2 1',False)
        self.run_op('UsedBytes [] [] []',0)
        self.verify()

    def test_check(self):
        with base.tempfile.TemporaryDirectory() as tmp:
            p = base.Path(tmp)/'test.sla'
            for data in [HEADER,'SLA1 0 1',HEADER+';event 100 1',HEADER+';bone 1 1 0 0 0',
                         HEADER+';key 0 101 0 0 0',HEADER+';event 0 2147483648',
                         HEADER+';bind 0 0 0 0;bind 0 0 1 1',HEADER+';event 1 2'*257]:
                p.write_bytes(data.encode())
                result = base.sp.run([base.CLI,'sla-check',str(p)],capture_output=True,timeout=10)
                self.assertEqual(result.returncode == 0,data == HEADER,data[:80])


if __name__ == '__main__':
    unittest.main()
