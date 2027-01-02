"""Animated SLS skill emitters in console-only VM contexts."""
import unittest
import m20_6_composite as base


class Skills(unittest.TestCase):
    run_op = base.Composite.run_op
    verify = base.Composite.verify

    def setUp(self):
        base.Composite.setUp(self)
        base.Composite.sprite(self, 'dot', 'SLS1 2 2;loop 1;frame 40 1 1;clear #ffcc00ff;frame 60 1 1;clear #ffffffff')

    def make(self, kind, name='spark'):
        self.code.extend([f'    run {name}:I32 := (R.Skill [{kind} 1000 20] [dot] [])',
                          f'    when (eq {name} 0) do return 2 end'])

    def call(self, operation, valid=True):
        self.run_op(operation+' [] []',valid,'Bool')

    def info(self, field, value, i=0, name='spark'):
        self.run_op(f'SkillInfo [{name} {i} {field}] [] []',value)

    def test_presets(self):
        for kind,n in enumerate([12,8,16,10,12,18,24,1]):
            name = f'fx{kind}'
            self.make(kind,name)
            self.call(f'StepSkill [{name} 40 100 200]')
            self.info(0,n,name=name)
            self.info(5,1,name=name)
            self.call(f'StepSkill [{name} 960 100 200]')
            self.info(0,0,name=name)
            self.call(f'Release [{name}]')
            self.info(1,-1,name=name)
        self.verify()

    def test_world_and_time(self):
        self.make(6)
        self.call('StepSkill [spark 500 100 200]')
        self.info(2,150)
        self.info(3,200)
        self.info(5,0)
        self.call('StepSkill [spark -1 0 0]',False)
        self.call('StepSkill [spark 10 2147483647 0]',False)
        self.info(1,500)
        self.info(2,-1,24)
        self.call('StepSkill [spark 2147483647 0 0]')
        self.info(1,1000)
        self.verify()

    def test_bone(self):
        base.Composite.create(self)
        self.make(7)
        self.call('SetBone [actor 0 -1 10 20 90]')
        self.call('AttachSkill [spark actor 0 4 0]')
        self.call('StepSkill [spark 0 100 200]')
        self.info(2,110)
        self.info(3,224)
        self.call('SetBone [actor 0 -1 10 20 0]')
        self.call('StepSkill [spark 16 100 200]')
        self.info(2,114,1)
        self.info(3,220,1)
        self.call('Release [actor]')
        self.call('StepSkill [spark 16 0 0]',False)
        self.call('AttachSkill [spark 0 -1 2 3]')
        self.call('StepSkill [spark 0 0 0]')
        self.info(2,2)
        self.info(3,3)
        self.verify()

    def test_trail(self):
        self.make(7)
        self.call('StepSkill [spark 0 0 0]')
        self.call('StepSkill [spark 64 64 128]')
        self.info(0,5)
        self.info(2,32,2)
        self.info(3,64,2)
        self.call('StepSkill [spark 800 864 1728]')
        self.info(0,24)
        self.info(2,864,23)
        self.info(4,20,23)
        self.verify()

    def test_long_lifetime(self):
        for kind in (0,7):
            name = f'long{kind}'
            self.code.append(f'    run {name}:I32 := (R.Skill [{kind} 2147483647 16] [dot] [])')
            self.call(f'StepSkill [{name} 0 0 0]')
            self.call(f'StepSkill [{name} 2147483646 100 0]')
            offset = 19 if kind == 0 else 22*16
            self.info(5,int((2147483646+offset)%100>=40),1,name)
            self.call(f'StepSkill [{name} 1 0 0]')
            self.info(0,0,name=name)
        self.verify()

    def test_bounds_and_release(self):
        self.code.append('    run before:I32 := (R.UsedBytes [] [] [])')
        for args in ('8 100 1','0 0 1','0 1 257','-1 1 1'):
            self.run_op(f'Skill [{args}] [dot] []',0)
        self.make(0)
        self.call('AttachSkill [spark spark 0 0 0]',False)
        self.call('Release [spark]')
        self.run_op('UsedBytes [] [] []','before')
        self.verify()


if __name__ == '__main__':
    unittest.main()
