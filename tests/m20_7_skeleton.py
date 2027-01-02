"""Verify hierarchy, animation and rendered pixels in a console-only guest."""
import unittest
import m20_6_composite as base


class Rig(unittest.TestCase):
    run_op = base.Composite.run_op
    sprite = base.Composite.sprite
    part = base.Composite.part
    pixel = base.Composite.pixel
    verify = base.Composite.verify

    def setUp(self):
        base.Composite.setUp(self)
        base.Composite.create(self)

    def call(self, operation, args, expected=True):
        self.run_op(f'{operation} [actor {args}] [] []', expected, 'Bool')

    def point(self, bone, x, y, expected):
        for axis, value in enumerate(expected):
            self.run_op(f'BonePoint [actor {bone} {x} {y} {axis}] [] []',value)

    def test_chain(self):
        self.call('SetBone','0 -1 10 5 90')
        self.call('SetBone','1 0 4 0 -90')
        self.call('SetBone','2 1 3 2 0')
        self.point(2,2,1,(15,12,0))
        self.call('SetBone','0 -1 10 5 180')
        self.point(2,2,1,(3,10,90))
        self.call('SetBone','0 2 0 0 0',False)
        self.call('SetBone','3 3 0 0 0',False)
        self.call('SetBone','4 3 0 0 0',False)
        self.call('SetBone','32 -1 0 0 0',False)
        self.point(2,2,1,(3,10,90))
        self.verify()

    def test_keys(self):
        self.call('SetBone','0 -1 3 4 90')
        self.call('BoneKey','0 600 20 10 10')
        self.call('BoneKey','0 100 0 0 350')
        self.call('Pose','350 0')
        self.point(0,0,0,(10,5,0))
        self.call('Pose','850 1000')
        self.point(0,0,0,(10,5,0))
        self.call('Pose','1100 1000')
        self.point(0,0,0,(0,0,350))
        self.call('Pose','0 500',False)
        self.call('Pose','0 0')
        self.point(0,0,0,(0,0,350))
        self.call('Pose','2147483647 0')
        self.point(0,0,0,(20,10,10))
        self.call('BoneKey','0 600 12 4 45')
        self.point(0,0,0,(12,4,45))
        self.call('ClearBoneKeys','0')
        self.point(0,0,0,(3,4,90))
        self.verify()

    def test_pivot_and_swap(self):
        self.sprite('blade','SLS1 2 1;pixel 0 0 #ff0000ff;pixel 1 0 #00ff00ff')
        self.sprite('wand','SLS1 2 1;clear #0000ffff')
        self.call('SetBone','0 -1 2 2 90')
        self.part(0,'blade','0 0 0 2 1 0 0 0')
        self.call('BindPart','0 0 1 0')
        self.pixel(1,1,0,255)
        self.pixel(1,2,1,255)
        self.part(0,'wand','0 0 0 2 1 0 0 0')
        self.pixel(1,2,2,255)
        self.call('BindPart','0 1 0 0',False)
        self.pixel(1,1,2,255)
        self.call('BindPart','0 -1 0 0')
        self.pixel(1,1,3,0)
        self.pixel(1,0,2,255)
        self.verify()

    def test_interpolated_attachment(self):
        self.sprite('dot','SLS1 1 1;clear #ffffffff')
        self.part(2,'dot','0 0 0 1 1 0 0 0')
        self.call('SetBone','0 -1 0 0 0')
        self.call('SetBone','1 0 1 0 0')
        self.call('SetBone','2 1 1 0 0')
        self.call('BindPart','2 2 0 0')
        self.call('BoneKey','0 0 0 0 0')
        self.call('BoneKey','0 100 2 2 0')
        self.pixel(2,0,3,255)
        self.call('Pose','50 200')
        self.pixel(2,0,3,0)
        self.pixel(3,1,3,255)
        self.call('Pose','100 200')
        self.pixel(3,1,3,0)
        self.call('Pose','150 200')
        self.pixel(3,1,3,255)
        self.verify()

    def test_limits(self):
        self.call('SetBone','0 -1 0 0 0')
        for i in range(32):
            self.call('BoneKey',f'0 {i} {i} 0 0')
        self.call('BoneKey','0 32 0 0 0',False)
        self.call('BoneKey','0 31 200 0 0')
        self.call('Pose','31 0')
        self.point(0,0,0,(200,0,0))
        self.call('Release','')
        self.run_op('UsedBytes [] [] []',0)
        self.call('Pose','0 0',False)
        self.verify()

    def test_diagonal_and_detach(self):
        self.sprite('arm','SLS1 2 1;clear #ffffffff')
        self.part(0,'arm','0 0 0 2 1 0 0 0')
        self.call('SetBone','0 -1 1 1 0')
        self.call('BoneKey','0 0 1 1 0')
        self.call('BoneKey','0 100 1 1 60')
        self.call('Pose','50 0')
        self.point(0,10,0,(10,6,30))
        self.call('BindPart','0 0 0 0')
        self.pixel(1,1,3,255)
        self.pixel(2,2,3,0)
        self.call('Pose','-1 0',False)
        self.call('RemovePart','0')
        self.part(0,'arm','0 0 0 2 1 0 0 0')
        self.pixel(0,0,3,255)
        self.pixel(1,1,3,0)
        self.verify()

    def test_quota(self):
        self.call('SetBone','0 -1 0 0 0',False)
        self.pixel(0,0,3,0)
        self.verify(2048)


if __name__ == '__main__':
    unittest.main()
