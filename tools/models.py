"""Bake original parametric fish and UV atlases. Only Python's standard library is needed."""
from math import cos, sin, pi, exp, hypot, sqrt, atan2
from pathlib import Path
import sys

# Stations along the spine: x, dorsal contour, ventral contour, half thickness.
sections = [
    [(-125,6,10,2),(-121,-4,16,7),(-113,-17,23,12),(-100,-29,31,17),
     (-86,-39,37,21),(-66,-46,44,25),(-43,-50,47,27),(-20,-51,48,28),
     (3,-48,45,26),(24,-41,38,22),(43,-31,28,16),(60,-18,16,10),
     (72,-10,10,6),(83,-9,9,5)],
    [(-115,-3,10,4),(-111,-14,17,10),(-104,-24,24,16),(-92,-33,31,21),
     (-77,-38,36,24),(-60,-41,40,26),(-38,-42,41,27),(-16,-40,39,26),
     (6,-36,35,23),(24,-30,28,20),(40,-22,22,14),(55,-14,14,10),
     (66,-12,12,8),(76,-13,13,6)],
    [(-105,5,11,3),(-98,1,15,6),(-90,-4,20,9),(-81,-16,25,13),
     (-70,-33,33,17),(-56,-44,40,20),(-38,-50,46,22),(-16,-52,49,23),
     (5,-49,46,21),(25,-42,39,17),(40,-32,30,12),(51,-19,18,8),
     (60,-10,10,5),(69,-10,10,4)]
]
eyes=[(-91,-17,9),(-90,-12,10),(-66,-15,9)]
rates=[(1200,1600,700),(1370,1790,790),(1050,1450,630)]


# Order follows the display catalog. Longitudinal profiles scale independently.
for base,length,height,width in [(0,1,1,1),(2,1.08,.9,1),(1,1,.57,1.2),
        (1,.72,.79,.73),(1,1,.71,1.25),(0,1,1,1),(0,1,1,1),
        (1,.78,1.19,1.36),(1,.94,.94,1.1),(2,1,1.1,.86)]:
    sections.append([(round(x*length),round(t*height),round(b*height),round(r*width))
                     for x,t,b,r in sections[base]])
    x,y,r=eyes[base]
    eyes.append((round(x*length),round(y*height),round(r*.9)))
# Species-specific body stations, from snout to tail base.
sections[5]=[(-117,10,16,4),(-109,0,19,17),(-96,-10,20,26),(-78,-19,21,32),
             (-59,-22,21,32),(-39,-23,20,27),(-15,-18,18,21),(10,-10,14,15),
             (38,-5,11,10),(60,-7,10,7),(77,-10,11,5)]
sections[7]=[(-116,-8,11,9),(-110,-18,19,20),(-94,-26,24,28),(-76,-30,26,31),
             (-56,-27,25,30),(-31,-20,23,24),(0,-14,17,18),(33,-9,11,10),(72,-6,7,4)]
sections[10]=[(-100,2,9,4),(-93,-10,19,16),(-78,-27,32,26),(-62,-39,42,34),
              (-41,-48,47,40),(-22,-47,43,37),(-5,-37,33,27),(14,-23,19,16),(33,-13,11,9),(42,-13,8,6)]
sections[11]=[(-111,-4,7,4),(-101,-11,19,14),(-86,-28,27,23),(-65,-38,36,29),
              (-39,-42,39,30),(-12,-38,35,27),(15,-31,28,21),(37,-19,18,15),(57,-12,12,9),(70,-12,12,7)]
sections[12]=[(-126,15,19,2),(-120,12,20,3),(-98,8,20,5),(-86,-5,25,9),
              (-75,-25,33,14),(-60,-39,43,17),(-40,-51,52,20),(-15,-56,54,22),
              (9,-55,52,20),(30,-49,44,16),(47,-36,32,12),(63,-11,11,5),(74,-10,10,4)]
eyes[:3]=[(-94,-14,6),(-90,-10,7),(-67,-14,7)]
eyes[4:6]=[(-70,-13,7),(-80,-12,6)]
eyes[7]=(-92,-18,7)
eyes[10:]=[(-78,-7,8),(-81,-17,8),(-72,-13,6)]
# Halfmoon male: upturned lips, arched back and narrow caudal peduncle.
sections[6]=[(-118,-8,-5,2),(-116,-10,-1,4),(-111,-12,5,7),
             (-106,-15,9,10),(-100,-18,14,12),(-93,-21,18,14),
             (-86,-23,21,16),(-79,-25,24,17),(-71,-26,26,18),
             (-62,-27,27,18),(-52,-27,27,17),(-42,-26,25,16),
             (-32,-24,22,15),(-22,-21,18,13),(-12,-18,15,11),
             (-3,-15,12,9),(6,-12,10,7),(14,-10,9,6),(21,-10,10,5),(27,-12,12,4)]
eyes[6]=(-100,-7,6)
rates.extend([(620,720,500),(1120,1520,670),(640,830,480),(870,1200,620),
              (750,530,540),(410,470,330),(390,3200,590),(900,1340,650),
              (680,740,530),(1440,1820,820)])
pal=[((48,71,210),(255,159,249)),((0,104,56),(108,255,154)),
     ((21,20,36),(248,244,223)),((5,35,150),(20,226,255)),
     ((105,43,31),(255,177,100)),((62,75,27),(220,206,104)),
     ((202,69,5),(255,225,70)),((252,45,0),(255,193,42)),
     ((135,19,7),(255,223,169)),((255,142,0),(255,249,47))]

def pigment(k,x,y,h):
    a,b=pal[k-3]
    c=mix(a,b,h)
    if k==3:
        # Keep the oral arms separate from the radial canals of the bell.
        u,v=x+128,y+64
        if v>96:
            swirl=sin(.13*u+.4*v)
            return pack(mix((102,94,184),(224,235,255),.56+.35*swirl),1-.24*(v-97)/30)
        theta=2*pi*u/240
        q=12*theta+.22*sin(5*theta+.1*v)
        fork=.85*sat((v-33)/35)
        vein=max(cos(q-fork)**18,cos(q+fork)**18)
        rim=exp(-((v-92+1.2*cos(24*theta))/2.6)**2)
        petal=exp(-((hypot(19*sin(2*theta),v-38)-13)/2.5)**2)
        c=mix((149,163,236),(89,106,192),v/90)
        c=mix(c,(246,205,255),.84*petal+.32*vein)
        return pack(mix(c,(207,255,255),rim),1.18+.11*cos(theta*8)+.15*cos(v*.065))
    if k==4:
        c=mix((150,192,83),(12,75,67),sat((x+104)/148))
        c=mix(c,(162,234,166),.32*cos(1.22*y+.001*x*x)**6)
        c=mix(c,(237,254,223),1.6-hypot((x-52)/7,y/1.6))
    if k==5:
        stripe=abs(cos(.14*x-.079*y)) if x<-66 else abs(cos(.174*y+.041*x+.47*sin(x*.063)))
        c=mix(a,b,(stripe-.62)*9)
    if k==6:
        c=mix((205,196,253),(113,251,227),sat((x+100)/60))
        c=mix(c,(8,166,244),sat((x+55)/93)+.32*(1-h))
        c=mix(c,(255,244,230),.8*h**2+.38*sat((-x-86)/16))
        # Stagger the scale rows and highlight the curved trailing edges.
        row=round((y+.001*x*x)/4)
        dy=y+.001*x*x-4*row
        dx=(x+2.8*(row%2)+.32*dy*dy)%5.6
        glint=exp(-((dx-3.6)/.84)**2)
        light=1+sat((x+83)/15)*sat((25-x)/28)*(.28*glint-.18*exp(-((dx-5)/.66)**2))
        line=x+79+.024*(y-1)**2
        light-=.35*exp(-(line/1.25)**2-(y/14)**4)
        light-=.78*exp(-((y+6-.32*(x+118))/1.1)**2)*sat((-104-x)/5)
        c=mix(c,(211,244,255),.25*glint*sat((x+80)/19)*sat((25-x)/26))
        return pack(mix(c,(167,252,234),sat((x-3)/24)),light)
    if k==7:
        c=mix((134,74,54),(255,223,176),h)
        c=mix(c,(58,31,39),sat(2.1-hypot((x+2*sin(y))%9-4,y%7-3)))
    if k==8:
        # Staggered hexagonal scutes with growth rings and a pale marginal band.
        skin=y>=16
        warp=sin(.17*x+.13*y)+.45*sin(.37*y-.11*x)
        u,v=((x+.6*warp)/10,(y+.55*warp)/8) if skin else ((x+2*warp)/41,(y+23+warp)/20)
        col=round(u)
        du,dv=abs(u-col),abs(v-.5*col-round(v-.5*col))
        if du*1.5+dv>1:
            du,dv=1-du,.5-dv
        edge=max(2*dv,1.5*du+dv)
        base=mix((33,69,53),(140,169,82),.54+.26*cos(x*.31+y*.21)) if skin else (
            mix((56,48,23),(184,135,47),.46+.18*cos(edge*9)+.21*sin(x*.21+y*.31)+.08*cos(x*.7-y*.35)))
        grain=sin(x*.51+y*.39+warp)*cos(.19*y-.34*x)
        rings=cos(22*edge+warp)
        base=mix(base,(239,186,92),.17+.14*grain+.11*rings)
        c=mix(base,(37,27,19),.64*exp(-((edge-.86)/.07)**2))
        c=mix(c,(232,210,151),sat((edge-.89)*10))
        if not skin:
            c=mix(c,(255,222,145),sat((-y-28)*.8))
            c=mix(c,(65,42,19),sat(1.6-abs(y+28)))
        return pack(c)
    if k==9:
        stripe=cos(x*.49+.3*sin(y*.13))
        c=mix((157,52,7),(255,189,29),.73+.19*sin(.21*y)+.12*sin(x*.26))
        c=mix(c,(255,237,120),.52*stripe**10+.38*cos(.102*y)**14)
        spot=hypot((x+4*sin(.2*y))%11-5,(y+3*cos(.4*x))%15-7)
        c=mix(c,(255,247,188),.62*exp(-((spot-2)/.75)**2))
        return pack(mix(c,(98,41,14),sat(2-spot)),.94+.08*sin(.56*x+.1*y))
    if k==10:
        c=mix((221,58,2),(255,191,32),h)
        c=mix(c,(255,249,204),sat(3*h-2)+.38*exp(-((x+37)/19)**2))
    if k==11:
        q=x-.49*y+4*sin(.11*y+.05*x)
        c=mix((112,23,14),(255,237,201),sat(2+5*cos(.27*q)+2*cos(.81*q)))
    if k==12:
        band=min(abs(x+74+.24*y)-6,abs(x+34+.16*y)-8,abs(x-4+.12*y)-7,abs(x-45)-11)
        c=mix((58,34,22),(240,251,230),band-1)
        c=mix(c,(255,155,12),1-band)
        c=mix(c,(255,219,86),sat((abs(y)-40)/12))
        r=hypot(x-37,y+32)
        c=mix(c,(255,253,227),13-r)
        c=mix(c,(12,15,24),10-r)
    return c

def sat(x):
    return max(0,min(1,x))

def mix(a,b,t):
    t=sat(t)
    return tuple(x+(y-x)*t for x,y in zip(a,b))

def pack(rgb,gain=1,alpha=255):
    r,g,b=(max(0,min(255,round(x*gain))) for x in rgb)
    return (round(alpha)<<24)|(r<<16)|(g<<8)|b

def profile(k,x):
    for a,b in zip(sections[k],sections[k][1:]):
        if x<=b[0]:
            return mix(a[1:],b[1:],(x-a[0])/(b[0]-a[0]))
    return sections[k][-1][1:]

def body(k,x,y):
    # UV projected in the local side view so markings stay anchored during deformation.
    top,bottom,_=profile(k,x)
    h=sat((y-top)/(bottom-top))
    nose=sections[k][0][0]
    if k in (3,6,8,9): return pigment(k,x,y,h)
    if k>=4: c=pigment(k,x,y,h)
    elif k==0:
        c=mix((35,67,255),(5,163,255),h)
        arc=-31+.0028*(x+31)**2
        band=min(y-arc+13,arc+7-y,x+99)
        patch=min(x+49+.27*y,12-y-.004*(x-8)**2,y-arc-1)
        fork=min(x-11,10+.13*(x-32)-abs(y-1))
        hole=(1-hypot((x+6)/30,(y+10)/10))*11
        ink=min(max(band,patch,fork),-hole)
        c=mix(c,(7,15,57),.6+ink*.62)
        c=mix(c,(255,216,12),min(x-61-1.45*abs(y),9-abs(y)))
        c=mix(c,(69,218,255),.48*exp(-((y-arc-13)/4)**2)*sat((-x-21)/12))
    elif k==1:
        c=mix((255,78,5),(255,155,12),h)
        s=min(abs(x+64+.22*y-.004*y*y)-9,
              abs(x+6-.12*y+10*exp(-((y+7)/13)**2))-12,
              abs(x-56-.14*y)-6)
        c=mix(c,(28,17,27),2.8-s)
        c=mix(c,mix((249,253,255),(179,213,243),h),.6-s)
    else:
        c=mix((255,202,0),(249,252,19),h)
        c=mix(c,(255,252,149),.46*exp(-((y-4-.001*x*x)/2.8)**2))
        c=mix(c,(252,253,235),1.4-hypot((x-49)/8,(y-1)/1.6))
    # Gill cover, mouth, cheek stippling, small overlapping scales.
    gill=x-(eyes[k][0]+[23,18,17][k] if k<3 else eyes[k][0]+17)+.012*(y-3)**2
    g=sat((y+14)/10)*sat((34-y)/10)
    light=1-.37*g*exp(-(gill/1.25)**2)+.12*g*exp(-((gill+2)/1.4)**2)
    mouth=y-([9,6,9][k] if k<3 else 6)+.016*(x-nose-6)**2
    light*=1-.83*sat((14-x+nose)/5)*exp(-(mouth/1.1)**2)
    # Curved rows of scales. The stagger and highlights stay in model space.
    pitch=(5,5,5,0,5,7,0,6,0,0,7,6,5)[k]
    strength=(.41,.35,.41,0,.32,.21,0,.36,0,0,.85,.23,.36)[k]
    sy=(y+.0008*(x+25)**2+.44*sin(.065*x))/pitch
    row=round(sy)
    dy=sy-row
    sx=x/(pitch*1.2)+.5*(row%2)+.93*dy*dy
    dx=sx-round(sx)
    variation=sin(13*round(sx)+8.1*row)
    relief=strength*sat((gill+1)/16)*sat((sections[k][-1][0]-x)/15)
    # Keep the black palette markings and false eye dark.
    if k in (0,12): relief*=sat((max(c)-32)/115)
    highlight=exp(-((dx+.20)/.17)**2)*(.72-.53*dy+.23*variation)
    light+=relief*(.28*highlight-.20*exp(-(dx/.14)**2)+.04*variation)
    glint=(255,245,172) if k in (1,2,10,12) else (176,243,255)
    c=mix(c,glint,relief*highlight*(.22+.22*exp(-((h-.33)/.2)**2)))
    cheek=exp(-((gill+8)/9)**2-((y-4)/12)**2)
    light+=cheek*(.09*cos(.48*y+.08*x)+.16*cos(1.04*x+.3*y)**6)
    if k==2: light+=.05*cos(.83*y+.02*x)**4
    light+=.17*exp(-((h-.25)/.16)**2)-.18*h**4
    light+=.055*sin(.52*x+sin(.33*y))*exp(-((h-.23)/.28)**2)
    return pack(c,light)

def fin(k,kind,t,d):
    # Four strips in the atlas: dorsal, caudal, pectoral and pelvic.
    # Primary and branching rays are wide enough for 64-texel fin strips.
    ray=t*(15,12,9,6)[kind]+.15*sin(d*4+t*9)
    split=.24*sat((d-.42)*2.7)
    branch=max(cos(pi*(ray-split))**6,cos(pi*(ray+split))**6)
    light=.85+.16*branch+.05*cos(ray*2*pi)+.035*sin(13*t+5*d)
    if k>=3:
        c=mix(*pal[k-3],d)
        if k==4: c=mix((18,66,56),(101,165,95),.3+.32*d+.13*cos(t*78))
        if k==5: c=mix(*pal[2],.5+3*cos(t*25+d*9))
        if k==6:
            # Fork each ray in the outer membrane and keep the rim translucent.
            q=t*[10,14,8,3][kind]+.16*sin(5*d+9*t)
            split=.24*sat((d-.32)*2.6)
            rib=max(cos(pi*(q-split))**10,cos(pi*(q+split))**10)
            fold=cos(2*pi*q+2*d)
            c=mix((189,255,232),(10,225,252),sat(1.65*d))
            c=mix(c,(14,106,246),d**3)
            c=mix(c,(202,253,255),.46*rib+.3*sat((d-.92)*14))
            # Fine cyan striations over the broad folds.
            c=mix(c,(143,245,255),.17*sat((d-.3)*3)*cos(pi*(2*q+d*.17))**6)
            light=.92+.072*fold+.038*sin(31*t+3*d)
        if k==7:
            c=mix((230,206,155),(22,43,145),sat(4*d-2.6))
            c=mix(c,(35,22,38),sat(2.7-hypot((t*64+3*sin(d*29))%7-3,d*63%8-4)))
            c=mix(c,(78,192,255),sat(32*d-30))
        if k==10: c=mix((242,84,4),(255,219,141),d**1.8)
        if k==11:
            c=mix((98,24,20),(255,228,200),sat(.5+2*cos(d*26+sin(15*t))))
            if kind in (1,2): c=mix((250,207,164),(47,14,16),sat(2-hypot(t*63%7-3,d*63%8-4)))
        if k==12:
            c=mix((255,185,17),(255,246,184),d**6)
            if kind==1: c=mix((25,19,26),(241,229,185),sat(9*d-2))
    elif k==0:
        c=mix((14,48,165),(34,126,255),d)
        if kind==1:
            c=mix((255,163,0),(255,244,20),d)
            c=mix(c,(6,14,55),(.09-min(t,1-t))*32)
        if kind==2:
            c=mix((24,117,251),(123,226,255),d)
            c=mix(c,(253,220,25),(d-.74)*10)
        if kind==3: c=(42,125,255)
        c=mix(c,(13,20,78),(d-.88)*16)
    elif k==1:
        c=mix((244,56,4),(255,128,10),d)
        c=mix(c,(26,17,28),(d-.68)*16)
        c=mix(c,(246,251,255),(d-.935)*20)
    else:
        c=mix((249,159,3),(255,251,14),d)
        c=mix(c,(255,255,177),(d-.93)*14)
    if k!=6:
        c=mix(c,(255,249,217) if k in (1,2,10,11,12) else (169,236,255),
              (.08+.16*d)*branch+.18*sat((d-.95)*20))
    return pack(c,light,225 if kind!=2 else 195)

def eye(k,x,y):
    r=hypot(x,y)
    # A dark limbal ring, radial iris fibres and two corneal reflections.
    iris=[(48,157,252),(255,133,21),(236,179,36),(0,0,0),(206,173,68),
          (175,181,168),(77,221,240),(230,142,70),(169,139,66),(255,169,52),
          (255,191,42),(196,93,55),(226,175,54)][k]
    a=atan2(y,x)
    fibre=.78+.13*sin(19*a+3*r)+.09*cos(31*a)-.18*y
    c=mix((13,16,30),tuple(v*fibre for v in iris),(.98-r)*8)
    c=mix(c,(255,237,164),.54*exp(-((r-.65)/.07)**2))
    c=mix(c,(3,7,16),(.68-r)*13)
    c=mix(c,(82,155,196),.59*exp(-((y+.38+.27*x*x)/.22)**2)*sat(2-2*r))
    c=mix(c,(252,255,255),(.26-hypot(x+.26,y+.33))*10)
    c=mix(c,(191,241,255),(.16-hypot(x-.29,y-.31))*9)
    return pack(c)

def atlas(k):
    for j in range(128):
        yield [body(k,i-128,j-64) for i in range(256)]
    for j in range(64):
        yield [fin(k,i//64,(i%64)/63,j/63) for i in range(256)]
    for j in range(64):
        yield [eye(k,i/31.5-1,j/31.5-1) for i in range(64)]+[0]*192

def mesh(k,small=False):
    verts,faces=[],[]
    def point(x,y,z,normal,u,v,flap=0,gill=0):
        length=sqrt(sum(a*a for a in normal)) or 1
        bend=sat((x+56)/176)**1.55 if k==6 else sat((x+33)/(158-10*k))**2
        verts.append([round(p*16) for p in (x,y,z)]+[round(127*a/length) for a in normal]+
                     [round(u),round(v),round(bend*255),round(flap*255),round(gill*255)])
        return len(verts)-1
    def quad(a,b,c,d):
        faces.extend([(a,b,c),(a,c,d)])
    if k in (3,8,9):
        return special(k,verts,faces,point,quad,small)
    rings=[]
    n=8 if small else (16 if k==6 else 20)
    for x,top,bottom,r in sections[k]:
        ring=[]
        for j in range(n):
            a=2*pi*j/n
            y=(top+bottom-(bottom-top)*cos(a))/2
            z=r*sin(a)
            ny,nz=-cos(a)*2/(bottom-top),sin(a)/r
            left=profile(k,x-3)
            right=profile(k,x+3)
            dy=(right[0]-left[0])*(1+cos(a))/2+(right[1]-left[1])*(1-cos(a))/2
            nx=-(dy*ny+(right[2]-left[2])*sin(a)*nz)/6
            gill=exp(-((x-eyes[k][0]-20)/13)**2-(y/18)**2)
            if k in (0,1,2,4,5,7,10,11,12):
                z+=1.6*gill*sin(a)
            if k==6:
                gill=exp(-((x+80+.024*y*y)/5)**2-(y/15)**4)
                z+=3.4*gill*sin(a)
            ring.append(point(x,y,z,(nx,ny,nz),x+128,y+64,gill=gill))
        if rings:
            prev=rings[-1]
            for j in range(n):
                quad(prev[j-1],ring[j-1],ring[j],prev[j])
        rings.append(ring)
    for end,sign in [(0,-1),(-1,1)]:
        x,t,b,_=sections[k][end]
        center=point(x,(t+b)/2,0,(sign,0,0),128+x,64+(t+b)/2)
        for j in range(n):
            a,b=rings[end][j-1],rings[end][j]
            faces.append((center,a,b) if sign<0 else (center,b,a))
    # Small convex corneas tilted toward the snout.
    for side in [-1,1]:
        x,y,r=eyes[k]
        t,b,w=profile(k,x)
        z=w*sqrt(1-((2*y-t-b)/(b-t))**2)+1
        center=point(x-1,y,side*(z+4),(-.35,0,side),32,224)
        rim=[]
        socket=[]
        for j in range(8 if small else 20):
            a=j*pi/(4 if small else 10)
            dx,dy=r*cos(a),r*sin(a)
            rim.append(point(x+dx,y+dy,side*(z+.39*dx+.16*dy),(-.35,0,side),
                             31.5+31.5*cos(a),223.5+31.5*sin(a)))
            # Close the gap between the cornea and the cheek at oblique angles.
            socket.append(point(x+.95*dx,y+.95*dy,side*(z+.39*dx+.16*dy-6),
                                (cos(a),sin(a),.15*side),0,192))
        for j in range(8 if small else 20):
            a,b=rim[j-1],rim[j]
            faces.append((center,a,b) if side>0 else (center,b,a))
            if side>0: quad(b,a,socket[j-1],socket[j])
            else: quad(a,b,socket[j],socket[j-1])
    opaque=len(faces)
    def fan(kind,curves,side=1):
        prev=None
        if small and len(curves)>5 and not (k==11 and kind==2):
            curves=curves[::2]+(curves[-1:] if len(curves)%2==0 else [])
        for i,(base,edge) in enumerate(curves):
            row=[]
            steps=(1 if k==11 and kind in (0,2) else 2) if small else ((5,6,3,4)[kind] if k==6 else 3)
            for j in range(steps+1):
                d=j/steps
                x,y,z=mix(base,edge,d)
                if k==6:
                    z+=d**1.6*(5*sin(i*1.7+d)+3*sin(i*.67-3*d))
                    if kind==1: x-=5*sin(pi*d)
                    if kind==0: x-=9*sin(pi*d)
                if kind==2: z+=sin(d*pi)*3
                if kind==0: z+=sin(d*pi)*1.8
                row.append(point(x,y,side*z,(0,-.28,side),64*kind+63*i/(len(curves)-1),
                                 128+63*d,d if kind==2 else 0))
            if prev:
                for j in range(steps): quad(prev[j],row[j],row[j+1],prev[j+1])
            prev=row
    if k==6:
        # Independent dorsal and anal silhouettes meet the semicircular tail.
        for side in (-1,1):
            rows=[]
            for i in range(23):
                t=i/22
                start=-43 if side<0 else -69
                x=start+(23-start)*t
                top,bot,_=profile(k,x)
                edge=start+(91-start)*t
                height=24+62*sin(pi*t*.88)**.68+2*sin(34*t)+1.3*sin(59*t)
                rows.append(((x,top+4 if side<0 else bot-4,0),(edge,side*height,0)))
            fan(0,rows)
            fan(2,[((-81,1+i,16),(-64+22*sin(i*pi/11),4+i*3,29)) for i in range(11)],side)
            fan(3,[((-83+i*2,19,9),(-59+i*1.6,57+16*sin(i*pi/4),18)) for i in range(5)],side)
        rows=[]
        for i in range(41):
            a=(i-20)*pi/40
            r=89+1.6*sin(i*2.42)+1.2*cos(i*.91)
            rows.append(((21,10*sin(a),0),(26+r*cos(a),r*sin(a),0)))
        fan(1,rows)
        return verts,faces,opaque
    if k>=4:
        for sign in (-1,1):
            rows=[]
            for i in range(21):
                t=i/20
                x=-56+110*t
                top,bot,_=profile(k,x)
                y=top if sign<0 else bot
                height={4:34,5:43,7:17,10:42,11:24,12:20}[k]
                lift=height*sin(pi*t)**.71
                if k in (5,10): lift*=1.8*(1-t) if sign<0 else .25
                if k==11 and sign<0: lift*=.65
                if k==12: lift*=.5+t
                rows.append(((x,y-sign*4,0),(x+16*t,y+sign*(3+lift),0)))
            fan(0,rows)
            rows=[]
            x=eyes[k][0]+24
            for i in range(25):
                t=i/24
                w=sin(t*pi)**.75
                base=(x,2+t*12,profile(k,x)[2]-3)
                if k==7:
                    edge=(x+19+123*t,5+49*w+13*t,31+88*w+(4 if i%2 else 0))
                elif k==11:
                    length=.42 if i%2 else 1
                    edge=(x+length*(28+89*sin(t*pi/2)),8+length*(75*cos(t*pi*.87)),29+length*(39+45*w))
                elif k==5:
                    edge=(x+19+48*t,17+14*w,24+41*w)
                else:
                    edge=(x+22+26*w-12*t,-3+39*t,profile(k,x)[2]+10+9*w)
                rows.append((base,edge))
            fan(2,rows,sign)
            if k in (5,10,11,12):
                x=-37
                y=profile(k,x)[1]
                fan(3,[((x+i*4,y-7,8),(x+18+i*7,y+6+13*sin(i*pi/4),21)) for i in range(5)],sign)
        # Individual spines with independent roots and pointed tips.
        if k in (7,11):
            for i in range(13 if k==11 else 2):
                x=-70+8*i
                y=profile(k,x)[0]
                h=33+31*sin(i*pi/13) if k==11 else 43-19*i
                fan(0,[((x+j*2,y+6,0),(x+6+2*i+j*.55,y-h+abs(j-1)*5,3*sin(i))) for j in range(3)])
        root=sections[k][-1][0]
        for sign in ((-1,1) if k==10 else (1,)):
            rows=[]
            for i in range(25):
                h=i/12-1
                length={4:39,5:46,7:42,10:82,11:44,12:39}[k]
                edge=length*(1-.23*h*h) if k in (11,12) else length*(.74+.26*h*h)
                if k==10: edge=length*(.56+.46*sin(abs(h)*2.1))+4*sin(10*h)
                height={4:37,5:29,7:23,10:51,11:34,12:30}[k]
                rows.append(((root-6,h*9,0),(root+edge,h*height+(sign*7 if k==10 else 0),29 if k==10 else 0)))
            fan(1,rows,sign)
        return verts,faces,opaque
    for s in [-1,1]:
        outline=[
            [(-95,-28),(-66,-54),(-34,-67),(0,-69),(33,-61),(61,-41),(77,-17),(69,-8)],
            [(-79,-33),(-58,-56),(-40,-63),(-19,-56),(-6,-41),(8,-45),(30,-43),(49,-33),(59,-13)],
            [(-71,-27),(-58,-63),(-36,-83),(-8,-88),(22,-79),(45,-59),(61,-31),(59,-9)]
        ][k]
        curves=[]
        # Interpolate the dorsal contour with smooth tangents.
        smooth=[]
        for i in range(len(outline)-1):
            a,b,c,d=outline[max(0,i-1)],outline[i],outline[i+1],outline[min(len(outline)-1,i+2)]
            for t in (0,.5):
                smooth.append(tuple(.5*(2*q+(r-p)*t+(2*p-5*q+4*r-u)*t*t+
                                    (3*q-p-3*r+u)*t**3) for p,q,r,u in zip(a,b,c,d)))
        for x,y in smooth+[outline[-1]]:
            top,bottom,_=profile(k,x)
            curves.append(((x,(top+4 if s<0 else bottom-4),0),
                           (x+max(0,x)*.10,abs(y)*s*(1 if s<0 else .89),0)))
        fan(0,curves)
    root=sections[k][-1][0]
    curves=[]
    for i in range(13):
        h=i/6-1
        x=[114+11*h*h,116-16*h*h,106+3*h*h][k]
        curves.append(((root-6,h*9,0),(x,h*[41,31,39][k],0)))
    fan(1,curves)
    for s in [-1,1]:
        base=[-60,-58,-46][k]
        fan(3,[((base+5,31,10),(base+12,42,14)),
               ((base+10,36,10),(base+29,58,18)),
               ((base+16,36,9),(base+38,47,12))],s)
        curves=[]
        for i in range(9):
            a=i/8
            curves.append(((base+2*sin(a*pi),1+a*15,[25,25,21][k]),
                           (base+34+15*sin(a*pi)-11*a,-4+39*a,38-7*a+10*sin(a*pi))))
        fan(2,curves,s)
    return verts,faces,opaque


def special(k,verts,faces,point,quad,small):
    # Sweep elliptical sections normal to a curved path in the XY plane.
    def sweep(path,n=8,part=0):
        if small:
            n=max(4,n//2)
            if k==3 and part==1: path=path[::2]+path[-1:]
        for i,(x,y,z,r,w) in enumerate(path):
            a,b=path[max(0,i-1)],path[min(len(path)-1,i+1)]
            dx,dy=b[0]-a[0],b[1]-a[1]
            length=hypot(dx,dy) or 1
            t=i/(len(path)-1)
            row=[]
            # Duplicate the bell seam so UVs never sweep across the whole atlas.
            seam=k==3 and part==0
            for j in range(n+int(seam)):
                angle=2*pi*j/n
                u,v=cos(angle),sin(angle)
                nx,ny=dy*u/length,-dx*u/length
                uv=(244*t,63+60*u)
                if k==3: uv=(240*t,98+j*8) if part else (j*240/n,1.18*(y+103))
                if k==8 and part==0:
                    uv=(128+x,39+39*u)
                    ny*=1 if u>0 else .42
                if k==8 and part==3: uv=(124+68*t,103+22*u)
                if part==2: uv=(2+60*t,224-30*u)
                row.append(point(x+r*nx,y+r*ny,z+w*v,(nx,ny,v*r/max(1,w)),
                                 *uv,flap=t if part==1 else 0,gill=1 if part==1 else 0))
            if i:
                for j in range(int(seam),n+int(seam)): quad(prev[j-1],row[j-1],row[j],prev[j])
            prev=row
    if k==3:
        for j in range(0,16,2 if small else 1):
            a=j*pi/8
            path=[]
            for i in range(10):
                r=(9+3*sin(i*2) if j%4==0 else 1.4)*(1-i/11)
                path.append(((22 if j%4==0 else 65)*cos(a)+7*sin(i+a),-30+i*(14 if j%4==0 else 6+j%4),(22 if j%4==0 else 65)*sin(a)+6*cos(i+a),r,r))
            sweep(path,4,1)
        sweep([(0,-102,0,0,0),(0,-96,0,32,32),(0,-78,0,58,58),
               (0,-54,0,70,70),(0,-32,0,73,73),(0,-25,0,68,68),(0,-30,0,59,59)],24)
        return verts,faces,0
    if k==8:
        shell=[(-81,0,0),(-76,14,29),(-65,26,46),(-48,37,59),
               (-26,46,68),(0,49,71),(23,46,68),(45,38,59),
               (66,25,45),(81,13,28),(92,6,14),(98,0,0)]
        sweep([(x,9,0,r,w) for x,r,w in shell],16)
        head=[(-126,-3,0),(-123,-6,9),(-120,-10,15),(-109,-12,20),
              (-96,-11,19),(-85,-6,14),(-71,0,13),(-51,5,15)]
        sweep([(x,y,0,r,r) for x,y,r in head],12,3)
        # Cross sections along the span of the broad foreflippers and short hind paddles.
        for side in (-1,1):
            for limb in [
                [(-48,9,32,13),(-54,14,52,18),(-54,23,68,23),(-49,33,80,22),
                 (-38,44,92,18),(-26,47,102,13),(-16,49,111,6),(-8,49,115,0)],
                [(48,12,28,11),(56,16,41,15),(65,18,51,17),(74,21,60,16),
                 (80,23,65,12),(87,25,69,7),(92,26,71,0)]]:
                for i,(x,y,z,w) in enumerate(limb):
                    t=i/(len(limb)-1)
                    row=[]
                    for j in range(4 if small else 8):
                        a=j*pi/(2 if small else 4)
                        u,v=-side*sin(a),-cos(a)
                        row.append(point(x+w*u,y+w*.35*v,z*side,(.4*u,v,.22*side),
                                         126+70*t,103+22*u,flap=t,gill=1 if limb[0][0]<0 else .5))
                    if i:
                        for j in range(4 if small else 8): quad(prev[j-1],row[j-1],row[j],prev[j])
                    prev=row
        ex,ey,ez=-115,-17,17
    else:
        path=[(-79,-49,0),(-78,-49,7),(-73,-52,6),(-57,-65,6),(-47,-69,10),
              (-36,-76,18),(-22,-79,21),(-9,-78,20),(4,-70,17),(13,-56,14),
              (13,-42,13),(7,-29,17),(-2,-14,22),(-8,3,27),(-5,19,22),
              (5,32,16),(19,40,12),(33,43,10)]
        for i in range(23):
            a=.22+i*.337
            r=32-i*1.23
            path.append((33+r*sin(a),75-r*cos(a),9-i*.39))
        sweep([(x,y,0,r,.83*r) for x,y,r in path],10)
        # Coronet and bony dorsal projections.
        for x,y,dx,dy,r in [(-26,-90,-5,-18,6),(-17,-89,3,-19,8),(-9,-87,10,-18,6),
                             (5,-72,19,-8,6),(18,-55,15,-1,5),(19,-43,13,2,5),
                             (15,-31,13,4,5),(13,-17,13,5,5)]:
            sweep([(x,y,0,r,r),(x+dx*.55,y+dy*.55,0,r*.65,r*.65),
                   (x+dx,y+dy,0,0,0)],5)
        ex,ey,ez=-37,-78,15
    for d in (-1,1):
        sweep([(ex+i,ey,d*ez,r,r) for i,r in [(-6,0),(-4,5),(0,6),(4,5),(6,0)]],8,2)
    opaque=len(faces)
    if k==9:
        for i in range(13):
            a=point(10,-29+i*4,0,(0,0,1),i*5,128)
            b=point(16+24*sin(i*pi/12)+2*(i%2),-28+i*4,0,(0,0,1),i*5,190,flap=1)
            if i: quad(a-2,b-2,b,a)
    return verts,faces,opaque

# Lift midtones before quantization, keeping black and white fixed.
display_curve = [round(255*(i/255)**0.82) for i in range(256)]

def rgb565(c):
    r,g,b=(display_curve[(c>>shift)&255] for shift in (16,8,0))
    c=(r<<16)|(g<<8)|b
    return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31)

def generate(path):
    with Path(path).open('w',encoding='ascii') as out:
        def array(typ,name,rows,scope='static '):
            print(scope+'const '+typ+' '+name+'[] = {',file=out)
            for row in rows: print(','.join(row)+',',file=out)
            print('};',file=out)
        print('#include "fish/model.h"',file=out)
        array('int16_t','sine_table',[[str(round(sin(i*pi/512)*16384)) for i in range(1024)]],'')
        entries=[]
        reduced=[]
        for k in range(13):
            motion={3:1,8:2,9:3,6:5,10:4,7:6,11:6}.get(k,0)
            verts,faces,opaque=mesh(k)
            assert len(faces)<=2200 and len(verts)<=1200 and all(0<=a<=255 for row in verts for a in row[6:])
            for typ,prefix,items in [('Vertex','v',verts),('Face','f',faces)]:
                array(typ,prefix+str(k),[['{'+','.join(map(str,row))+'}'] for row in items])
            array('uint16_t','tex'+str(k),([hex(rgb565(c)) for c in row] for row in atlas(k)))
            entries.append(['{v%d,f%d,tex%d,%d,%d,%d,%d,%d,%d,%d}'%
                            (k,k,k,len(verts),len(faces),opaque,*rates[k],motion)])
            v,f,o=mesh(k,True)
            assert len(v)<=450 and len(f)<=850
            assert all(0<=a<=255 for row in v for a in row[6:])
            assert all(0<=idx<len(v) for tri in f for idx in tri)
            for typ,prefix,items in [('Vertex','sv',v),('Face','sf',f)]:
                array(typ,prefix+str(k),[['{'+','.join(map(str,row))+'}'] for row in items])
            reduced.append(['{sv%d,sf%d,tex%d,%d,%d,%d,%d,%d,%d,%d}'%
                            (k,k,k,len(v),len(f),o,*rates[k],motion)])
        array('Fish','tank_models',reduced,'')
        data=(Path(__file__).resolve().parents[1]/'main/fish/catalog.dat').read_bytes()
        assert len(data)==5826*len(entries)
        offsets=[str(k*5826) for k in range(len(entries))]
        array('Fish','models',entries,'')
        array('uint32_t','offsets',[offsets],'')
        array('uint8_t','catalog',(map(str,data[p:p+128]) for p in range(0,len(data),128)),'')

if __name__=='__main__':
    generate(sys.argv[1])
