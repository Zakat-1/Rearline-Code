"""Regression checks for the editor practice bench. Run with python Tests/PracticeTests.py."""
from pathlib import Path
import math
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Studio'/'Content'/'Python'))
from rearline_dynamics import Machine, DT, STANCES, WEIGHT

class Physics(unittest.TestCase):
    def drive(self,sim,seconds,hz=60,**controls):
        for _ in range(round(seconds*hz)):
            sim.advance(1/hz,**controls)
    def test_idle(self):
        sim=Machine()
        self.drive(sim,3)
        self.assertAlmostEqual(sum(sim.load),WEIGHT,delta=.1)
        self.assertLess(abs(sim.v),.01)
        self.assertLess(sim.load[1],sim.load[0])
    def test_all_stances(self):
        values=[]
        for i in range(len(STANCES)):
            sim=Machine()
            self.drive(sim,2,stance=i)
            self.assertFalse(sim.crash)
            self.assertTrue(all(x>0 for x in sim.load))
            self.assertLess(math.dist(sim.pose[0],STANCES[i][0]),.001)
            values.append(sim.balance)
        self.assertEqual(len(set(round(b,4) for b in values)),len(STANCES))
    def test_keyboard_releases(self):
        sim=Machine()
        self.drive(sim,1,gas=1,left=True,right=True)
        self.assertLess(sim.gas,.04)
        self.assertLess(sim.v,.1)
        self.assertTrue(min(sim.hands)>.97)
    def test_not_animated(self):
        sim=Machine(2)
        self.drive(sim,2,lean=-1)
        self.assertEqual(sim.best,0)
        self.drive(sim,3,lean=-1,gas=1)
        self.assertTrue(sim.crash)
        self.assertGreater(sim.best,.3)
    def test_landing(self):
        sim=Machine(2)
        for _ in range(720):
            sim.advance(DT,gas=1,lean=-1)
            if sim.pitch>math.radians(15):break
        self.assertGreater(sim.gap[1],.17)
        compression=[]
        for _ in range(360):
            sim.advance(DT,rear=.72)
            compression.append(sim.compression[1])
        self.assertFalse(sim.crash)
        self.assertGreater(max(compression),compression[-1]+.01)
        self.assertGreater(sim.load[1],0)
    def test_roll(self):
        sim=Machine(2)
        sim.rollrate=.19
        self.drive(sim,2)
        self.assertTrue(sim.crash)
    def test_step_and_balance(self):
        results=[]
        for hz in (30,60,90,144,240):
            sim=Machine()
            self.drive(sim,6,hz,gas=1,lean=-1)
            self.assertEqual(sim.steps,2160)
            self.assertGreater(sim.clock,4.)
            self.assertGreater(sim.meters,15.)
            self.assertGreater(sim.gap[1],.4)
            self.assertFalse(sim.crash)
            results.append((sim.x,sim.z,sim.pitch,sim.v,sim.rpm))
        self.assertEqual(len(set(results)),1)
    def test_turn_and_braking(self):
        sim=Machine()
        self.drive(sim,3,gas=.85,steer=.55)
        self.assertGreater(sim.y,.5)
        v=sim.v
        self.drive(sim,2,rear=.9,front=.8)
        self.assertLess(abs(sim.v),v*.25)
if __name__=='__main__':unittest.main(verbosity=2)
