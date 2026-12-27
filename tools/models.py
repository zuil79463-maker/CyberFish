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
sections[5]=[(-121,13,17,6),(-116,10,18,13),(-107,4,18,20),(-96,-4,18,25),
             (-85,-12,18,29),(-75,-16,18,31),(-63,-17,18,32),(-50,-17,18,29),
             (-36,-16,17,25),(-15,-13,15,20),(10,-9,12,15),(38,-6,9,10),
             (60,-7,9,7),(77,-9,10,5)]
sections[7]=[(-122,3,9,7),(-117,0,11,13),(-106,-7,14,19),(-95,-14,16,24),
             (-83,-21,18,28),(-70,-22,20,31),(-57,-22,22,30),(-42,-21,22,28),
             (-25,-17,20,24),(-5,-13,16,19),(16,-10,12,14),(37,-7,9,9),
             (56,-6,7,6),(73,-7,7,4)]
sections[10]=[(-100,2,9,4),(-93,-10,19,16),(-78,-27,32,26),(-62,-39,42,34),
              (-41,-48,47,40),(-22,-47,43,37),(-5,-37,33,27),(14,-23,19,16),(33,-13,11,9),(42,-13,8,6)]
sections[11]=[(-113,-4,3,7),(-108,-6,10,14),(-101,-9,16,19),(-93,-17,21,23),
              (-82,-28,25,27),(-70,-35,31,30),(-55,-39,34,31),(-38,-40,35,30),
              (-16,-37,32,27),(6,-30,26,22),(26,-22,18,16),(44,-13,12,11),
              (58,-10,10,8),(70,-11,11,7)]
sections[12]=[(-126,15,19,2),(-120,12,20,3),(-98,8,20,5),(-86,-5,25,9),
              (-75,-25,33,14),(-60,-39,43,17),(-40,-51,52,20),(-15,-56,54,22),
              (9,-55,52,20),(30,-49,44,16),(47,-36,32,12),(63,-11,11,5),(74,-10,10,4)]
eyes[:3]=[(-94,-14,6),(-90,-10,7),(-67,-14,7)]
eyes[4:6]=[(-70,-13,7),(-80,-9,6)]
eyes[7]=(-85,-11,7)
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

def carapace(x,y,warp):
    # Five vertebral and four lateral scutes per half, plus the narrow rim.
    seeds=((-67,16),(-34,15),(3,14),(39,15),(73,15),
           (-52,-7),(-14,-8),(25,-7),(61,-6))
    px=x+1.5*warp
    py=y+.9*warp
    first=second=1e6
    for sx,sy in seeds:
        distance=hypot(px-sx,1.35*(py-sy))
        if distance<first:
            first,second=distance,first
            cx,cy=sx,sy
        elif distance<second:
            second=distance
    seam=min((second-first)*.5,abs(py+19))
    if py<-19:
        cx=14*round(px/14)
        cy=-24
        seam=min(seam,7-abs(px-cx))
    # Keratin fibres radiate from an off-centre growth point on each plate.
    a=atan2(py-cy+2,px-cx-4)
    mottling=sin(.16*x+.32*y+warp)*cos(.27*x-.14*y)
    streak=sin(11*a+.72*warp)+.38*cos(23*a+.33*first)
    amber=.45+.19*sin(cx*.36+cy)+.24*mottling+.09*streak
    base=mix((33,44,28),(172,112,47),amber)
    grain=sin(2.31*x+.7*y)*cos(1.72*y+.43*x)
    wear=.09+.045*grain+.095*max(0,streak)**2+.06*cos(1.6*seam+warp)
    c=mix(base,(207,162,89),wear)
    return pack(c,1-.58*exp(-(seam/.95)**2)+.14*exp(-((seam-1.6)/.7)**2))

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
        # Unwrap each half of the skull from crown to chin.
        face=sat((-x-54)/25)
        if x<=-50:
            top,bottom,_=profile(k,x)
            blend=sat((-x-50)/13)
            angle=pi*sat((y-top*(1-blend)+54*blend)/((bottom-top)*(1-blend)+108*blend))
            y=(top+bottom-(bottom-top)*cos(angle))/2
        if face:
            width=profile(k,x)[2]*sin(angle)
            line=width-.13*(x+88)+1.4*sin(.14*x+.13*width)
            mask=.48+2.3*cos(.44*line)
        flank=y+.105*(x+55)+1.5*sin(.084*x+.12*y)+.0008*(x+25)**2
        bar=.224*flank-.19*min(0,x+54+.013*y*y)+.1*sin(.51*x+.34*y)
        pattern=.47+2.6*cos(2*bar)
        if face: pattern=pattern*(1-face)+face*mask
        c=mix(a,b,pattern)
        if face:
            c=mix(c,(39,34,36),face*sat((angle-1.64)*1.7))
            lip=exp(-((angle-1.96)/.19)**2)*sat((-100-x)/12)
            c=mix(c,(188,161,128),.65*lip)
        plate=flank/5
        seam=x/8+.5*(round(plate)%2)+.55*abs(plate-round(plate))
        light=1+sat((x+70)/16)*(.15*sin(2*pi*seam)-.16*cos(pi*plate)**12)
        light+=.09*sin(2.2*x+sin(y))*cos(1.7*y)
        light-=.72*exp(-((y-16)/.9)**2)*sat((-102-x)/9)
        return pack(c,light)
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
        c=mix((109,64,44),(255,224,161),h)
        c=mix(c,(249,211,147),.38*cos(.24*x+.18*y)**4)
        spot=hypot((x+2*sin(.42*y))%10-5,(y+2*cos(.33*x))%8-4)
        c=mix(c,(56,31,30),sat(2.5-spot))
        if x<-55:
            ridge=y+9-.008*(x+81)**2
            c=mix(c,(255,214,153),.58*exp(-(ridge/1.6)**2))
            c=mix(c,(75,34,25),.62*exp(-((ridge-2)/1.4)**2))
    if k==8:
        skin=y>=16
        warp=sin(.17*x+.13*y)+.45*sin(.37*y-.11*x)
        if y<-26:
            # Paired plastron plates and a segmented band around the shell.
            joint=x+4*cos(y*.2)
            if y>-32:
                return pack(mix((67,48,27),(179,132,70),.51+.32*cos(.45*joint)+.13*warp))
            seam=abs(sin(.112*joint))
            return pack(mix((116,83,47),(232,200,141),.8+.1*warp-.54*exp(-(seam/.18)**2)-.33*exp(-((y+63)/2)**2)))
        if not skin: return carapace(x,y,warp)
        u,v=(x+.8*warp)/10,(y+.65*warp)/8
        col=round(u)
        du,dv=abs(u-col),abs(v-.5*col-round(v-.5*col))
        if du*1.5+dv>1:
            du,dv=1-du,.5-dv
        edge=max(2*dv,1.5*du+dv)
        base=mix((24,32,26),(117,114,67),.43+.33*cos(x*.31+y*.21))
        grain=sin(x*.51+y*.39+warp)*cos(.19*y-.34*x)
        rings=cos(22*edge+warp)
        base=mix(base,(239,186,92),.17+.14*grain+.11*rings)
        c=mix(base,(37,27,19),.64*exp(-((edge-.86)/.07)**2))
        c=mix(c,(232,210,151),sat((edge-.89)*10))
        if x<-45:
            # Face atlas runs from crown to throat on each side of the head.
            jaw=40+.17*(x+120)+1.4*cos(.24*(x+125))
            c=mix(c,(238,211,153),sat((y-42)/5))
            c=mix(c,(196,161,105),sat((-x-110)/10)*sat((y-29)/6))
            c=mix(c,(40,25,17),sat((-x-103)/6)*exp(-((y-jaw)/1.05)**2))
            c=mix(c,(14,12,11),sat(2-hypot((x+124)/1.65,(y-32)/1.65)))
        return pack(c)
    if k==9:
        # Atlas U follows the spine, V runs from belly to dorsal ridge.
        s=x+128
        grain=sin(.37*s+.15*y)*cos(.21*s-.26*y)
        band=s+.8*cos(.14*y)+.45*grain
        ridge=cos(.105*y+.21*sin(.25*s))**10
        ring=cos(pi*band/6)**10
        c=mix((134,51,14),(252,175,38),.6+.22*sin(.14*s)+.19*grain-.003*y)
        c=mix(c,(255,225,143),sat((-y-20)/39)*sat((s-64)/24)*sat((146-s)/24))
        c=mix(c,(255,219,108),.38*ridge+.25*ring)
        spot=hypot((s+1.5*sin(.27*y))%12-6,((y+4*sin(.26*s))%27-13)*.48)
        c=mix(c,(99,41,12),.65*sat(2.45-spot))
        c=mix(c,(255,245,189),sat(1.4-spot))
        if s<4: c=mix((48,22,11),(255,197,87),s/4)
        return pack(c,1-.21*cos(pi*(band-1.5)/6)**10+.05*grain)
    if k==10:
        c=mix((221,58,2),(255,191,32),h)
        c=mix(c,(255,249,204),sat(3*h-2)+.38*exp(-((x+37)/19)**2))
    if k==11:
        q=x-.36*y+3*sin(.095*y+.045*x)+.55*sin(.38*y+.17*x)
        if x<-63:
            q+=sat((-63-x)/16)*(.92*y+.008*y*y)
        phase=.29*q+.42*sin(.09*x)
        pale=max(sat(.16+2.7*cos(phase)),sat(1-25*(cos(phase)+.82)**2))
        chestnut=mix((67,13,14),(179,57,25),.55+.24*cos(.17*y)+.18*sin(.35*q))
        if x<-70:
            top,bottom,width=profile(k,x)
            lateral=width*sqrt(max(0,1-((2*y-top-bottom)/(bottom-top))**2))
            mask=sat((-70-x)/16)
            cheek=cos(.56*lateral+.14*(x+88)+.12*y)
            pale=pale*(1-mask)+mask*sat(.33+2*cheek)
        c=mix(chestnut,(250,222,178),pale)
        c=mix(c,(42,13,13),sat((-94-x)/8)*exp(-((y-1-.24*(x+112))/1.25)**2))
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
    if k in (3,5,6,8,9): return pigment(k,x,y,h)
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
    if k==11: mouth=y-1-.24*(x+112)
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
        if k==5:
            band=(d*(3,4,3,2)[kind]+.55*t+.12*sin(7*t+3*d)+.05*branch)
            c=mix(*pal[2],.45+2*cos(2*pi*band))
            rib=max(branch,sat(1-18*t))
            return pack(mix(c,(235,228,202),.28*rib),.76+.37*rib,185+65*rib)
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
            c=mix((142,73,44),(245,201,135),d)
            if kind==2:
                # Staggered dark ocelli, blue crescents and a luminous fin margin.
                row=round(d*8)
                dx=(t*11+.5*(row%2)+.15*sin(17*d))%1-.5
                r=hypot(dx,(d*8-row)*.86)
                c=mix((246,215,157),(60,40,70),sat(1.7*d-.32))
                c=mix(c,(29,18,39),sat((.38-r)*12))
                c=mix(c,(32,156,245),sat((.23-r)*11)*sat(3*d-.55))
                c=mix(c,(15,28,112),sat((d-.75)*13))
                c=mix(c,(39,189,255),sat((d-.89)*23))
                c=mix(c,(14,34,82),sat((d-.97)*36))
                light=.9+.17*cos(t*pi*16)**6
            elif kind==3: c=(252,229,177)
            else: c=mix(c,(60,31,29),.85*cos(10*t+7*d)**8)
        if k==10: c=mix((242,84,4),(255,219,141),d**1.8)
        if k==11:
            stripe=sat(.25+2*cos(d*32+1.7*sin(9*t)))
            c=mix((74,20,20),(254,218,169),stripe)
            if kind in (1,2):
                ray=t*(12 if kind==2 else 10)
                rib=cos(pi*ray)**8
                spot=hypot((ray+.5*round(8*d))%1-.5,(8*d)%1-.5)
                membrane=mix((210,156,117),(58,18,18),sat(2.1-7*spot))
                c=mix(membrane,c,rib if kind==1 else max(rib,sat(2-3*d)))
                light=.76+.32*rib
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

def mesh(k,small=False,stretch=None):
    verts,faces=[],[]
    def point(x,y,z,normal,u,v,flap=0,gill=0,offset=(0,0,0)):
        if stretch is not None:
            stretch.append(tuple(round(d) for d in offset))
        length=sqrt(sum(a*a for a in normal)) or 1
        bend=sat((x+56)/176)**1.55 if k==6 else sat((x+33)/(158-10*k))**2
        if k in (7,11) and flap: bend=0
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
            if k==5:
                flat=.28*sat((5-x)/55)
                y+=flat*(bottom-top)*sin(a)**2*max(0,-cos(a))/2
                z*=1+flat*cos(a)**2
            if k==7 and x < -42:
                # Flatten the bony skull and jaw, blending into the round trunk.
                flat=.46*sat((-42-x)/28)
                y-=flat*(bottom-top)*cos(a)*sin(a)**2/2
                z*=1+flat*cos(a)**2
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
            v=10+108*min(j,n-j)*2/n if k==5 and x<=-63 else y+64
            ring.append(point(x,y,z,(nx,ny,nz),x+128,v,gill=gill))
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
        if k==7: z+=5
        if k==5: z+=3
        tilt=.82 if k==5 else .65 if k==11 else .39
        normal=(-.82 if k==5 else -.35,0,side)
        center=point(x-(3 if k==5 else 1),y,side*(z+4),normal,32,224)
        rim=[]
        socket=[]
        for j in range(8 if small else 20):
            a=j*pi/(4 if small else 10)
            dx,dy=r*cos(a),r*sin(a)
            rim.append(point(x+dx,y+dy,side*(z+tilt*dx+.16*dy),normal,
                             31.5+31.5*cos(a),223.5+31.5*sin(a)))
            # Close the gap between the cornea and the cheek at oblique angles.
            socket.append(point(x+.95*dx,y+.95*dy,side*(z+tilt*dx+.16*dy-6),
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
            steps=(1 if k==11 else 2) if small else ((5,6,3,4)[kind] if k==6 else 3)
            for j in range(steps+1):
                d=j/steps
                x,y,z=mix(base,edge,d)
                if k==6:
                    z+=d**1.6*(5*sin(i*1.7+d)+3*sin(i*.67-3*d))
                    if kind==1: x-=5*sin(pi*d)
                    if kind==0: x-=9*sin(pi*d)
                if kind==2: z+=sin(d*pi)*3
                if kind==0: z+=sin(d*pi)*1.8
                reach=d*.57 if k==11 and kind==2 and i%2 else d
                row.append(point(x,y,side*z,(0,-.28,side),64*kind+63*i/(len(curves)-1),
                                 128+63*reach,reach if kind==2 else 0))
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
    if k==7:
        # Two lobes on each side, with a rigid shoulder and a cupped rear fan.
        for side in (-1,1):
            count,steps=(16,2) if small else (32,5)
            rim=[]
            for i in range(count+1):
                t=i/count
                a=pi*t
                root=(-73+27*t,4+12*t,27-5*t)
                edge=(-61+84*(1-cos(a)),19+48*sin(a)+9*cos(a),
                      42+70*sin(a)+11*cos(a))
                row=[]
                for j in range(steps+1):
                    d=j/steps
                    x,y,z=mix(root,edge,d)
                    y+=sin(pi*d)*(5*cos(a)-8)+d*d*1.4*cos(32*a)
                    z+=sin(pi*d)*9
                    row.append(point(x,y,side*z,(.2*cos(a),-.8,side*.6),
                                     128+63*t,128+63*d,flap=d))
                if i:
                    for j in range(steps): quad(prev[j],row[j],row[j+1],prev[j+1])
                prev=row
                rim.append((x,y,z))
            for i in range(1,count,2 if small else 3):
                x,y,z=rim[i]
                ids=[point(x+dx,y+dy,side*(z+dz),(0,-1,side),211,175,flap=1)
                     for dx,dy,dz in [(-1,-1,-1),(1,0,0),(5,6,8)]]
                faces.append(tuple(ids))
            fan(2,[((-75+i,9+i,29),(-82+5*i,35+9*sin(i*pi/6),51),)
                   for i in range(7)],side)
    if k==5:
        # Tall leading spine, concave trailing membrane and separate adipose fin.
        rows=[]
        for i in range(17):
            t=i/16
            x=-44+60*t
            rows.append(((x,profile(k,x)[0]+3,0),
                         (-20+49*t,-55+56*t-10*t*t+2*(i%2),0)))
        fan(0,rows)
        fan(0,[((37+i*4,-4,0),(46+3*i,-17+2*i,0)) for i in range(5)])
        fan(3,[((9+i*4,9,0),(26+4*i,25-3*i,0)) for i in range(5)])
        for side in (-1,1):
            for kind,x,length,width in [(2,-60,62,43),(3,-19,43,29)]:
                rows=[]
                for i in range(13):
                    t=i/12
                    w=profile(k,x)[2]
                    rows.append(((x+14*t,6+7*t,w-7-6*t),
                                 (x+length*(.72+.34*sin(2*t))-(i%2)*2,
                                  32-15*t+4*sin(pi*t),w+width*(1-t**1.6))))
                fan(kind,rows,side)
        fan(1,[((71,8*h,0),(108+12*h*h-3*h,28*h,0))
               for h in (i/12-1 for i in range(25))])
        return verts,faces,opaque
    if k>=4:
        for sign in (-1,1):
            rows=[]
            for i in range(21):
                t=i/20
                x=(-38+90*t) if k==7 else -56+110*t
                if k==11: x=(16 if sign<0 else 5)+(36 if sign<0 else 42)*t
                top,bot,_=profile(k,x)
                y=top if sign<0 else bot
                height={4:34,7:17,10:42,11:24,12:20}[k]
                lift=height*sin(pi*t)**.71
                if k==10: lift*=1.8*(1-t) if sign<0 else .25
                if k==11: lift*=1.3-.65*t
                if k==12: lift*=.5+t
                rows.append(((x,y-sign*4,0),(x+16*t,y+sign*(3+lift),0)))
            fan(0,rows)
            rows=[]
            if k==7: continue
            x=eyes[k][0]+24
            for i in range(25):
                t=i/24
                w=sin(t*pi)**.75
                base=(x,2+t*12,profile(k,x)[2]-3)
                if k==11:
                    length=.57 if i%2 else 1
                    base=(x+7*t,15-18*t,26)
                    edge=(base[0]+length*(14+83*sin(t*pi*.76)),
                          base[1]+length*(61*cos(t*pi)+5*sin(t*14)),
                          26+length*(39+42*w))
                else:
                    edge=(x+22+26*w-12*t,-3+39*t,profile(k,x)[2]+10+9*w)
                rows.append((base,edge))
            fan(2,rows,sign)
            if k==11:
                # Paired supraorbital cirri and shorter jaw tassels.
                fan(0,[((-84+j*2,-20,20),(-89+4*j,-46-8*(j%2),27+j*2))
                       for j in range(3)],sign)
                fan(3,[((-104+j*2,9,12),(-109+j*4,25-4*j,18))
                       for j in range(3)],sign)
            if k in (10,11,12):
                x=-37
                y=profile(k,x)[1]
                fan(3,[((x+i*4,y-7,8),(x+18+i*7,y+6+13*sin(i*pi/4),21)) for i in range(5)],sign)
        # Individual spines with independent roots and pointed tips.
        if k in (7,11):
            for i in range(13 if k==11 else 2):
                x=-70+8*i
                y=profile(k,x)[0]
                if k==11:
                    h=27+40*sin(pi*(i+2)/15)
                    tip=x-19+5*i
                    fan(0,[((x+j*3,y+5,0),(tip+j*1.1,y-h+abs(j-1)*8,
                            7*sin(i*2.3))) for j in range(3)])
                else:
                    fan(0,[((x+j*2,y+6,0),(x+17+2*i+j*.75,y-43+19*i+abs(j-1)*5,3*sin(i))) for j in range(3)])
        root=sections[k][-1][0]
        for sign in ((-1,1) if k==10 else (1,)):
            rows=[]
            for i in range(25):
                h=i/12-1
                length={4:39,7:42,10:82,11:44,12:39}[k]
                edge=length*(1-.23*h*h) if k in (11,12) else length*(.74+.26*h*h)
                if k==10: edge=length*(.56+.46*sin(abs(h)*2.1))+4*sin(10*h)
                height={4:37,7:23,10:51,11:34,12:30}[k]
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
        if k==9 and small and part==3: n=3
        for i,(x,y,z,r,w) in enumerate(path):
            a,b=path[max(0,i-1)],path[min(len(path)-1,i+1)]
            dx,dy=b[0]-a[0],b[1]-a[1]
            length=hypot(dx,dy) or 1
            t=i/(len(path)-1)
            row=[]
            # Duplicate the bell seam so UVs never sweep across the whole atlas.
            seam=k==3 and part==0
            # Translate each cross-section as a unit, preserving its thickness.
            offset=(0,0,0)
            if part==4:
                offset=(x-path[0][0],y-path[0][1],0)
            elif k==9 and part==0 and i>=24:
                offset=(x-path[24][0],y-path[24][1],0)
            for j in range(n+int(seam)):
                angle=2*pi*j/n
                u,v=cos(angle),sin(angle)
                nx,ny=dy*u/length,-dx*u/length
                uv=(244*t,63+60*u)
                if k==9:
                    if part==3: uv=(44+8*t,86+25*u)
                    else: uv=(5*i,123-120*min(j,n-j)/n)
                if k==3: uv=(240*t,98+j*8) if part else (j*240/n,1.18*(y+103))
                if k==8 and part==0:
                    uv=(128+x,39+39*u)
                    ny*=1 if u>0 else .42
                if part==4: uv=(200+50*t,103+21*u)
                if part==2: uv=(2+60*t,224-30*u)
                normal_x=nx
                if k==8 and part==0:
                    # Include the fore/aft slope without shifting the shell vertices.
                    normal_x=-((b[3]-a[3])*ny*ny+(b[4]-a[4])*v*v*.56)/length
                row.append(point(x+r*nx,y+r*ny,z+w*v,(normal_x,ny,v*r/max(1,w)),
                                 *uv,flap=t if part==1 else 0,gill=1 if part==1 else 0,offset=offset))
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
        shell=[(-81,0,0),(-76,13,29),(-65,24,47),(-48,32,62),
               (-26,38,69),(0,40,71),(23,37,66),(45,30,56),
               (66,21,41),(81,12,26),(92,6,13),(98,0,0)]
        sweep([(x,9,0,r,w) for x,r,w in shell],20)
        # A tapering tail emerges beneath the rear of the shell.
        sweep([(65,20,0,7,8),(78,21,0,6,7),(91,20,0,4,5),
               (103,17,0,2.5,3),(115,14,0,0,0)],8,4)
        # Fixed transverse rings preserve the hooked beak as the neck slopes down.
        head=[(-127,-2,-2,0),(-124,-10,3,10),(-120,-15,6,15),
              (-114,-20,8,19),(-105,-23,9,21),(-96,-21,10,20),
              (-88,-16,11,17),(-80,-10,13,15),(-70,-7,16,16),(-54,-7,20,19)]
        n=8 if small else 20
        for i,(x,top,bottom,w) in enumerate(head):
            row=[]
            for j in range(n):
                a=2*pi*j/n
                y=(top+bottom-(bottom-top)*cos(a))/2
                nx=-(.95 if x<-119 else .38 if x<-104 else 0)
                row.append(point(x,y,w*sin(a),(nx,-cos(a),sin(a)),
                                 128+x,81+44*min(j,n-j)*2/n))
            if i:
                for j in range(n): quad(prev[j-1],row[j-1],row[j],prev[j])
            prev=row
        # Cross sections along the span of the broad foreflippers and short hind paddles.
        for side in (-1,1):
            for limb in [
                [(-48,9,32,13),(-58,12,51,17),(-65,19,68,22),(-63,27,82,22),
                 (-53,34,96,18),(-39,38,108,13),(-24,40,116,6),(-13,40,119,0)],
                [(48,12,28,11),(56,16,41,15),(65,18,51,17),(74,21,60,16),
                 (80,23,65,12),(87,25,69,7),(92,26,71,0)]]:
                for i,(x,y,z,w) in enumerate(limb):
                    t=i/(len(limb)-1)
                    row=[]
                    for j in range(4 if small else 8):
                        a=j*pi/(2 if small else 4)
                        u,v=-side*sin(a),-cos(a)
                        row.append(point(x+w*u,y+w*(.28*v+.23*u*t),z*side,(.4*u,v,.22*side),
                                         126+70*t,103+22*u,flap=t,gill=1 if limb[0][0]<0 else .5,
                                         offset=(x-limb[0][0],y-limb[0][1],side*(z-limb[0][2]))))
                    if i:
                        for j in range(4 if small else 8): quad(prev[j-1],row[j-1],row[j],prev[j])
                    prev=row
        ex,ey,ez=-112,-11,17
    else:
        path=[(-83,-49,0),(-82,-50,6),(-78,-53,5),(-67,-60,5),(-55,-67,6),
              (-47,-71,9),(-39,-75,15),(-30,-78,18),(-20,-79,19),(-10,-77,18),
              (0,-72,16),(8,-63,14),(12,-53,12),(12,-43,12),(9,-34,14),
              (4,-25,16),(-2,-16,19),(-7,-6,22),(-9,4,24),(-8,14,24),
              (-4,23,21),(3,31,17),(12,37,14),(22,41,12),(33,43,10)]
        for i in range(1,26):
            a=i*.33
            r=32-i*1.08
            path.append((33+r*sin(a),75-r*cos(a),9.7*(1-i/25)**.76))
        sweep([(x,y,0,r,r*(.75 if 13<=i<=21 else .86)) for i,(x,y,r) in enumerate(path)],12)
        # Coronet and bony dorsal projections.
        for x,y,dx,dy,r in [(-27,-90,-5,-15,6),(-20,-92,4,-21,8),(-12,-90,12,-16,6),
                             (6,-74,14,-9,5),(18,-57,12,-3,4),(19,-43,10,1,4),
                             (15,-31,10,3,4)]:
            sweep([(x,y,0,r,r),(x+dx*.55,y+dy*.55,0,r*.65,r*.65),
                   (x+dx,y+dy,0,0,0)],6,3)
        ex,ey,ez=-38,-78,12
    for d in (-1,1):
        sweep([(ex+i,ey,d*ez,r,r) for i,r in [(-6,0),(-4,5),(0,6),(4,5),(6,0)]],8,2)
    opaque=len(faces)
    if k==9:
        for side in (0,-1,1):
            count=5 if small else 16
            for i in range(count+1):
                t=i/count
                spread=sin(pi*t)**.75
                if side:
                    root=(-18+8*t,-70+9*t,10*side)
                    edge=(-14+14*t,-66+16*t,(13+16*spread)*side)
                else:
                    root=(12-5*t,-28+52*t,0)
                    edge=(17+19*spread+1.5*(i%2),-26+54*t,0)
                u=(128 if side else 0)+63*t
                a=point(*root,(0,-.3,side or 1),u,128)
                b=point(*edge,(0,-.3,side or 1),u,190,flap=.48 if side else .68)
                if i: quad(a-2,b-2,b,a)
    return verts,faces,opaque

# Lift midtones before quantization, keeping black and white fixed.
display_curve = [round(255*(i/255)**0.82) for i in range(256)]

def rgb565(c):
    r,g,b=(display_curve[(c>>shift)&255] for shift in (16,8,0))
    c=(r<<16)|(g<<8)|b
    return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31)

def tail_root(vertices):
    # The second fin strip is the caudal fan. All rays start on the same plane.
    roots={v[0] for v in vertices if 64<=v[6]<128 and v[7]==128}
    if not roots:
        return 0
    assert len(roots)==1, roots
    return roots.pop()

def generate(path):
    with Path(path).open('w',encoding='ascii') as out:
        def array(typ,name,rows,scope='static '):
            print(scope+'const '+typ+' '+name+'[] = {',file=out)
            for row in rows: print(','.join(row)+',',file=out)
            print('};',file=out)
        print('#include "fish/model.h"',file=out)
        array('int16_t','sine_table',[[str(round(sin(i*pi/512)*16384)) for i in range(1024)]],'')
        def stretch_data(name,offsets):
            if not any(any(row) for row in offsets): return '0'
            assert all(-128<=v<=127 for row in offsets for v in row)
            array('Stretch',name,[['{'+','.join(map(str,row))+'}'] for row in offsets])
            return name
        entries=[]
        reduced=[]
        for k in range(13):
            motion={3:1,8:2,9:3,6:5,10:4,7:7,11:6}.get(k,0)
            offsets=[]
            verts,faces,opaque=mesh(k,stretch=offsets)
            assert len(faces)<=2200 and len(verts)<=1200 and all(0<=a<=255 for row in verts for a in row[6:])
            for typ,prefix,items in [('Vertex','v',verts),('Face','f',faces)]:
                array(typ,prefix+str(k),[['{'+','.join(map(str,row))+'}'] for row in items])
            array('uint16_t','tex'+str(k),([hex(rgb565(c)) for c in row] for row in atlas(k)))
            entries.append(['{v%d,f%d,tex%d,%d,%d,%d,%d,%d,%d,%d,%d,%s}'%
                            (k,k,k,len(verts),len(faces),opaque,*rates[k],motion,tail_root(verts),stretch_data('stretch'+str(k),offsets))])
            offsets=[]
            v,f,o=mesh(k,True,offsets)
            assert len(v)<=450 and len(f)<=850
            assert all(0<=a<=255 for row in v for a in row[6:])
            assert all(0<=idx<len(v) for tri in f for idx in tri)
            for typ,prefix,items in [('Vertex','sv',v),('Face','sf',f)]:
                array(typ,prefix+str(k),[['{'+','.join(map(str,row))+'}'] for row in items])
            reduced.append(['{sv%d,sf%d,tex%d,%d,%d,%d,%d,%d,%d,%d,%d,%s}'%
                            (k,k,k,len(v),len(f),o,*rates[k],motion,tail_root(v),stretch_data('small_stretch'+str(k),offsets))])
        array('Fish','tank_models',reduced,'')
        data=(Path(__file__).resolve().parents[1]/'main/fish/catalog.dat').read_bytes()
        assert len(data)==5824*len(entries)
        offsets=[str(k*5824) for k in range(len(entries))]
        array('Fish','models',entries,'')
        array('uint32_t','offsets',[offsets],'')
        array('uint8_t','catalog',(map(str,data[p:p+128]) for p in range(0,len(data),128)),'')

if __name__=='__main__':
    generate(sys.argv[1])
