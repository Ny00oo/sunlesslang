"""Controller timeline, independent of display rate and event consumption."""
import unittest
import m20_9_controller as base


class Timeline(unittest.TestCase):
    setUp = base.Controller.setUp
    state = base.Controller.state
    run_op = base.Controller.run_op
    verify = base.Controller.verify
    call = base.Controller.call

    def query(self, op, expected, arg=''):
        self.run_op(f'{op} [actor{arg}] [] []', expected)

    def test_frame_partitions(self):
        for steps in [[200], [0,10,9,1,80,100], [33,33,34,33,33,34]]:
            with self.subTest(steps=steps):
                self.setUp()
                self.state(0,0,extra=';hitoff 20 2;event 0 8;sound 10 5;effect 10 4;hiton 10 2')
                self.call('PlayState','0 0')
                now = 0
                expected = [(t+ms,k,v) for t in (0,100,200)
                            for ms,k,v in [(0,1,8),(10,2,5),(10,3,4),(10,4,2),(20,5,2)]]
                for dt in steps:
                    now += dt
                    self.call('StepState',str(dt))
                    count = sum(t<=now for t,k,v in expected)
                    self.query('PendingEvents',count)
                    for _ in range(count):
                        t,k,v = expected.pop(0)
                        self.query('NextEvent',k)
                        for field,value in enumerate((v,t,k,now-t)):
                            self.query('LastEvent',value,f' {field}')
                    self.query('NextEvent',0)
                    self.query('HitActive',int(10<=now%100<20),' 2')
                self.verify()

    def test_interrupt(self):
        self.state(0,0,priority=1,extra=';hiton 0 31;sound 20 3')
        self.state(1,0)
        self.state(2,0,priority=2,extra=';effect 0 9')
        self.call('PlayState','0 0')
        self.call('StepState','50')
        self.call('PlayState','1 0',False)
        self.call('PlayState','0 0')
        self.query('PendingEvents',2)
        self.query('HitActive',1,' 31')
        self.call('PlayState','2 100')
        self.query('LastEvent',-1,' 0')
        self.query('HitActive',0,' 31')
        self.query('NextEvent',3)
        self.query('NextEvent',0)
        self.verify()

    def test_wrap_and_delay(self):
        self.state(0,0,extra=';hitoff 10 1;hiton 90 1')
        self.call('PlayState','0 0')
        self.call('StepState','95')
        self.call('StepState','10')
        self.query('HitActive',1,' 1')
        self.query('PendingEvents',2)
        self.call('StepState','5')
        self.query('HitActive',0,' 1')
        self.query('PendingEvents',3)
        self.query('NextEvent',5)
        self.query('LastEvent',100,' 3')
        self.verify()

    def test_end_and_restart(self):
        self.state(0,0,loop=0,extra=';sound 100 8')
        self.call('PlayState','0 0')
        self.call('StepState','100')
        self.query('NextEvent',2)
        self.call('StepState','100')
        self.query('NextEvent',0)
        self.call('PlayState','0 0')
        self.query('LastEvent',-1,' 0')
        self.call('StepState','100')
        self.query('NextEvent',2)
        self.verify()

    def test_bounds(self):
        self.query('NextEvent',-1)
        self.state(0,0)
        self.call('PlayState','0 0')
        self.query('NextEvent',0)
        self.query('HitActive',-1,' 32')
        self.query('LastEvent',-1,' 1')
        self.code.extend(['    let bad:Text := "bad.sla"',
                          '    let raw:Text := "SLA1 20 1;bone 0 -1 0 0 0;hiton 1 32"'])
        self.run_op('DefineAnimation [] [bad raw] []',False,'Bool')
        self.verify()


if __name__ == '__main__':
    unittest.main()
