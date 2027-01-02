"""State transitions and local-space blends, one and four threads."""
import unittest
import m20_6_composite as base


class Controller(unittest.TestCase):
    run_op = base.Composite.run_op
    verify = base.Composite.verify

    def setUp(self):
        base.Composite.setUp(self)
        base.Composite.create(self)

    def call(self, op, args, expected=True):
        self.run_op(f'{op} [actor {args}] [] []', expected, 'Bool')

    def info(self, field, value):
        self.run_op(f'StateInfo [actor {field}] [] []', value)

    def state(self, i, x, angle=0, priority=0, interrupt=1, loop=1, extra=''):
        data = f'SLA1 100 {loop};bone 0 -1 {x} 0 {angle};bone 1 0 10 0 0{extra}'
        self.code.extend([f'    let path{i}:Text := "s{i}.sla"',
                          f'    let data{i}:Text := "{data}"'])
        self.run_op(f'DefineAnimation [] [path{i} data{i}] []',True,'Bool')
        self.code.append(f'    run clip{i}:I32 := (R.OpenAnimation [] [path{i}] [])')
        self.call('SetState',f'{i} clip{i} {priority} {interrupt}')

    def point(self, bone, field, value):
        self.run_op(f'BonePoint [actor {bone} 0 0 {field}] [] []',value)

    def test_blend_and_interrupt(self):
        self.state(0,0,350)
        self.state(1,20,10)
        self.state(2,30,40)
        self.call('PlayState','0 250')
        self.info(5,0)
        self.call('PlayState','1 100')
        self.call('StepState','50')
        self.point(0,2,0)
        self.point(1,0,20)
        self.info(5,50)
        self.call('PlayState','2 100')
        self.point(0,0,10)
        self.call('StepState','50')
        self.point(0,0,20)
        self.point(0,2,20)
        self.call('StepState','50')
        self.point(0,0,30)
        self.verify()

    def test_priority(self):
        self.state(0,0)
        self.state(4,4,0,2,0,0)
        self.state(5,5,0,2)
        self.state(6,6,0,3,0,0)
        self.call('PlayState','4 0')
        self.call('PlayState','0 0',False)
        self.call('PlayState','5 0',False)
        self.call('PlayState','6 0')
        self.info(2,3)
        self.info(3,0)
        self.call('StepState','500')
        self.info(4,1)
        self.call('PlayState','0 0')
        self.info(0,0)
        self.verify()

    def test_lifetime(self):
        self.state(1,0,extra=';key 0 0 0 0 0;key 0 100 20 0 0')
        self.run_op('Release [clip1] [] []',True,'Bool')
        self.call('PlayState','1 0')
        self.call('StepState','50')
        self.call('PlayState','1 10')
        self.info(1,50)
        self.point(0,0,10)
        self.call('SetBone','0 -1 4 0 0')
        self.info(0,-1)
        self.call('StepState','10',False)
        self.verify()

    def test_invalid(self):
        self.info(0,-1)
        self.state(0,0)
        self.state(1,10,extra=';bone 2 0 0 0 0')
        self.state(2,20,extra=';bind 0 0 0 0')
        self.call('PlayState','0 0')
        self.call('SetState','0 clip1 0 1',False)
        self.call('SetState','8 clip1 0 1',False)
        self.call('PlayState','1 50',False)
        self.call('PlayState','2 0',False)
        self.call('PlayState','7 0',False)
        self.call('StepState','-1',False)
        self.info(0,0)
        self.call('PlayState','1 0')
        self.call('StepState','2147483647')
        self.call('StepState','1',False)
        self.verify()

    def test_actor_isolation(self):
        self.state(0,0)
        self.call('PlayState','0 0')
        self.code.append('    run other:I32 := (R.Composite [4 4] [] [])')
        self.run_op('SetState [other 0 clip0 1 0] [] []',True,'Bool')
        self.run_op('PlayState [other 0 0] [] []',True,'Bool')
        self.call('StepState','80')
        self.run_op('StateInfo [other 1] [] []',0)
        self.info(1,80)
        self.verify()


if __name__ == '__main__':
    unittest.main()
