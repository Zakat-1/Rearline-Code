"""S01 editor test bench. SI units, pitch nose up and roll to the right.
The shipping C++ solver is independent. This reduced model omits tyre thermal effects
and uses a single track approximation for lateral response.
"""
from math import sin, cos, tan, atan2, exp, sqrt, hypot, pi, radians
DT=1/360
BASE=1.255
RADII=(.238,.243)
WEIGHT=159*9.81
# hip, torso, left and right ankle anchors, estimated rider COM
SEAT=(.245,0,.892)
DECK=(.604,.142,.423)
KNEE=(-.095,-.11,.913)
LEFT=(.604,-.142,.423)
TOP=(.177,-.097,.89)
STANCES=[
 (SEAT,(.415,0,1.27),LEFT,DECK,(.41,0,.927)),
 ((.496,0,1.19),(.686,0,1.55),LEFT,DECK,(.54,0,1.2)),
 ((.18,0,1.67),(.26,0,2.07),TOP,(.177,.097,.89),(.209,0,1.65)),
 ((.345,0,1.23),(.575,0,1.567),KNEE,DECK,(.414,.012,1.262)),
 ((.256,0,1.25),(.518,0,1.564),KNEE,(-.095,.11,.913),(.342,0,1.3)),
 ((.153,0,1.21),(.49,0,1.447),TOP,(.177,.097,.89),(.361,0,1.244)),
 ((.39,.015,1.137),(.638,.013,1.468),TOP,DECK,(.481,-.023,1.168)),
 (SEAT,(.462,0,1.243),(-.273,-.649,.695),DECK,(.329,-.064,.95)),
 (SEAT,(.421,0,1.26),(.964,-.285,.686),(.964,.285,.686),(.464,0,.969)),
 ((.24,.099,.89),(.409,.091,1.264),(.231,.393,.379),(.523,.409,.392),(.352,.14,.95))]
def sat(x):return min(1.,max(0.,x))
def mix(x,y,t):return x+(y-x)*t
def smooth(x):
    t=sat(x)
    return t*t*(3-2*t)
def ground(x,y):
    return .002*sin(x*.53)*cos(y*.71)+.0015*sin(x*1.73+.27*y)
def blend(a,b,t):return tuple(mix(x,y,t) for x,y in zip(a,b))
class Machine:
    def __init__(self,mode=0):
        self.mode=mode
        self.t=0.
        self.x=-110.
        self.y=self.v=self.heave=self.pitch=self.rate=self.roll=self.rollrate=self.yaw=self.yawrate=0.
        self.com=(.439,0,.672)
        self.z=.627
        self.compression=[.039,.023]
        self.load=[1016.,544.]
        self.spin=[0.,0.]
        self.turn=[0.,0.]
        self.gap=[0.,0.]
        self.gas=self.rear=self.front=self.lean=self.shift=self.steer=0.
        self.stance=0
        self.pose=list(STANCES[0])
        self.hands=[0.,0.]
        self.rpm=1700.
        self.cvt=16.8
        self.crash=False
        self.clock=self.meters=self.last=self.remainder=self.best=0.
        self.balance=.85
        self.steps=0
    def advance(self,dt,**controls):
        if dt<0 or dt>.5:return
        self.remainder+=dt
        while self.remainder+1e-12>=DT:
            self.step(**controls)
            self.remainder-=DT
            self.steps+=1
    def step(self,gas=0,rear=0,front=0,steer=0,lean=0,shift=0,stance=0,left=False,right=False):
        if self.crash:return
        self.t+=DT
        self.stance=stance
        k=1-exp(-6.3*DT)
        for i,goal in enumerate(STANCES[stance]):
            self.pose[i]=blend(self.pose[i],goal,k)
        for i,free in enumerate((left,right)):
            self.hands[i]=mix(self.hands[i],float(free or stance==2),k)
        l,r=self.hands
        self.gas=mix(self.gas,sat(gas)*(1-r),1-exp(-DT*(8.4 if gas>self.gas else 17)))
        self.rear=mix(self.rear,sat(rear)*(1-l),1-exp(-DT*16))
        self.front=mix(self.front,sat(front)*(1-r),1-exp(-DT*16))
        self.lean=mix(self.lean,lean,k)
        self.shift=mix(self.shift,shift,k)
        self.steer=mix(self.steer,steer*.51*(1-(l+r)*.5)/(1+.051*self.v**2),1-exp(-DT*8))
        cx,cy,cz=self.pose[4]
        old=self.com
        self.com=((84*.465+75*(cx+.19*self.lean-.021*(l+r)))/159,
                  75*(cy+.185*self.shift+.03*(r-l))/159,
                  (84*.445+75*(cz-.045*abs(self.lean)))/159)
        mx,my,mz=self.com
        c,s=cos(self.pitch),sin(self.pitch)
        h=cos(self.roll)
        self.balance=atan2(mx-.075*self.compression[0],mz-.238-self.compression[0])
        # Engine speed, centrifugal clutch, ratio governor and wheel inertia.
        forecast=self.pitch+self.rate*.21
        gas=self.gas
        if self.mode==0:gas*=(.73+.27*sat(-self.lean))*(1-smooth((forecast-.43)/.33))
        rpm=self.rpm
        rad=pi/30
        ratio=(5900+gas*2300)*rad/max(1.,self.spin[0])
        self.cvt=mix(self.cvt,max(5.9,min(16.8,ratio)),1-exp(-DT*9))
        x=rpm/8100
        torque=gas*25*(.48+.52*exp(-((x-1)*2.65)**2))*(1-smooth((rpm-10380)/520))
        torque+=min(15.,max(0.,(1770-rpm)*.047))-2.875*x
        cap=41.25*smooth((rpm-4400)/2000)
        slip=(rpm*rad-self.cvt*self.spin[0])/(1/.018+self.cvt**2/.32)/DT
        clutch=max(-cap,min(cap,slip))
        if self.mode==0 and clutch>0:
            limit=WEIGHT*.238*(.55+.53*sat(-self.lean))*(1-smooth((forecast-.34)/.48))
            clutch=min(clutch,limit/(self.cvt*.935))
        self.rpm=max(0.,rpm+(torque-clutch)*DT/(.018*rad))
        drive=clutch*self.cvt*.935
        forward=-.32*self.v*abs(self.v)
        vertical=-WEIGHT
        moment=0
        # Contact at the tread, series tyre spring and damped fork or swingarm.
        for i,rad in enumerate(RADII):
            slope=-.29 if i else .075
            x0=BASE*i-mx
            z0=rad-mz
            arm=x0*c-z0*s
            depth=ground(self.x+arm*cos(self.yaw),self.y+arm*sin(self.yaw))-self.z-(x0*s+z0*c-rad+.05)*h+.05
            projection=(slope*s+c)*h
            spring=23500 if i else 26000
            damper=(1300 if i else 1600)/DT
            prev=self.compression[i]
            free=damper*prev/(damper+spring)
            comp=(178000*depth*projection+damper*prev)/(178000*projection**2+damper+spring)
            if depth<=free*projection:comp=free
            comp=max(0.,min(.088 if i else .098,comp))
            self.compression[i]=comp
            self.gap[i]=comp*projection-depth
            normal=self.load[i]=max(0.,-self.gap[i]*178000)
            arm+=(slope*c-s)*comp
            height=self.z+self.gap[i]
            vx=self.v+self.rate*(height-rad)+((comp-prev)*(slope*c-s)-(mx-old[0])*c+(mz-old[2])*s)/DT
            I=.265 if i else .32
            braking=self.front*420 if i else self.rear*340
            if not i and not self.mode:braking=max(braking,264*smooth((forecast-.757)/.183))
            omega=self.spin[i]+(0. if i else drive)*DT/I
            delta=(braking+.014*normal*rad+.18)*DT/I
            omega=max(0.,omega-delta) if omega>0 else min(0.,omega+delta)
            fmax=normal*1.29
            coeff=fmax*13/sqrt(1.7+vx*vx)
            fx=max(-fmax,min(fmax,coeff*(omega*rad-vx)/(1+coeff*DT*(rad**2/I+1/159))))
            omega-=fx*rad*DT/I
            forward+=fx
            vertical+=normal
            moment+=arm*normal+height*fx+I*(omega-self.spin[i])/DT
            self.turn[i]=(self.turn[i]+omega*DT)%(2*pi)
            self.spin[i]=omega
        self.rate+=DT*moment/(23+39.6*((cx-.465)**2+(cz-.445)**2))
        self.pitch+=DT*self.rate
        self.heave+=DT*vertical/159
        self.z+=DT*self.heave
        self.v+=DT*forward/159
        contact=sat(self.load[1]/240)
        self.yawrate=mix(self.yawrate,self.v*tan(self.steer)*contact/BASE+.053*self.roll,1-exp(-12*DT))
        self.yaw+=self.yawrate*DT
        lateral=self.yawrate*self.v
        roll_moment=(self.load[0]+self.load[1])*(mz*sin(self.roll)+my*h)-159*lateral*mz
        roll_moment-=self.yawrate*(.32*self.spin[0]+.265*self.spin[1])
        if self.mode!=2 and sum(self.load)>0:
            target=atan2(lateral,9.81)*.77+self.shift*.19
            gain=1.35 if not self.mode else 1.
            roll_moment+=gain*(4100*(target-self.roll)-480*self.rollrate)-WEIGHT*mz*sin(self.roll)
        self.rollrate+=DT*roll_moment/(10+39.6*(cz-.445)**2)
        self.roll+=self.rollrate*DT
        self.x+=cos(self.yaw)*self.v*DT
        self.y+=sin(self.yaw)*self.v*DT
        # Physical clearance of rack, both bar ends and floorboards.
        for px,py,pz,size in [(-.402,.12,.761,.017),(.967,.366,1.14,.026),(.49,.172,.23,.043)]:
            if self.z+((px-mx)*s+(pz-mz)*c)*cos(self.roll)-abs(sin(self.roll))*(py+abs(my))<size:self.crash=True
        if abs(self.x)>136 or abs(self.y)>26:self.crash=True
        if self.gap[1]>(.009 if self.clock else .035) and self.load[0]>12 and not self.crash:
            self.clock+=DT
            self.meters+=DT*abs(self.v)
            self.best=max(self.best,self.clock)
        elif self.clock:
            self.last=self.clock
            self.clock=self.meters=0.
