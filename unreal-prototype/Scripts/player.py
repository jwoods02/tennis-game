"""Build the editable weighted player and export its two kits. Run with Blender --background --python."""
from math import cos, sin, pi, tau, exp
from pathlib import Path
import struct

import bpy
import bmesh
from mathutils import Vector

project = Path(__file__).resolve().parents[1]
out = project / "Saved/Skin"
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.file_preview_type = "NONE"
scene = bpy.context.scene
scene.unit_settings.scale_length = .01

spine = ["Pelvis", "Waist", "Chest", "Neck", "Head"]
links = ["Collar", "Yoke", "Biceps", "Elbow", "Forearm", "Hand", "Socket", "Fold", "Thigh", "Knee",
         "Calf", "Shoe", "Toe"] + [f"{digit}.{i}" for digit in ("Index","Middle","Ring","Little","Thumb") for i in range(3)]
bones = spine + [name + side for side in (".L", ".R") for name in links]
pelvis, waist, chest, neck, head = range(5)


def mix(a, b, w):
    return tuple(x*(1-w)+y*w for x,y in zip(a,b))


def pigment(home, away=None):
    return tuple(int(h[i:i+2],16) for h in (home,away or home) for i in (0,2,4))


def shade(color, factor):
    return tuple(min(255,c*factor) for c in color)


skin = pigment("e29d70","a46140")
shadow = pigment("b9674e","75402f")
lip = pigment("86463a","522727")
hair = pigment("352329","20191e")
hairlight = pigment("523128","302628")
white = pigment("fcfbf6")
ice = pigment("d9e3ee")
nylon = pigment("a7bfda")
navy = pigment("0e1e38")
rubber = pigment("263248")
shirt = pigment("126bda","f24745")
sheen = pigment("33a1fd","ff8057")
panel = pigment("183f9c","ae193c")
hem = pigment("13295d","711f3a")
shorts = pigment("17284c","f0efe8")
sidepanel = pigment("203c74","cfd4e3")
lime = pigment("e1fa55","ffdc62")
band = pigment("fafcff","212035")
vertices, faces, colors, weights = [], [], [], []


def vertex(point, group, color):
    vertices.append(Vector(point))
    weights.append((group,group,0) if isinstance(group,int) else group)
    colors.append(color)
    return len(vertices)-1


def bridge(a,b,skip=()):
    for i in range(len(a)):
        if i not in skip:
            j = (i+1)%len(a)
            faces.append((a[i],a[j],b[j],b[i]))


def strip(rows, close=True):
    for a,b in zip(rows,rows[1:]):
        bridge(a,b)
    if close:
        faces.extend((tuple(reversed(rows[0])),tuple(rows[-1])))


def orbit(n, fn):
    return [vertex(*fn(tau*i/n)) for i in range(n)]


def oval(center, size, group, color, n=12, axis=(1,0,0), up=(0,0,1)):
    x, z = Vector(axis).normalized(), Vector(up).normalized()
    y = z.cross(x).normalized()
    x = y.cross(z)
    strip([orbit(n,lambda a: (Vector(center) + z*(size[2]*sin(v)) +
          (x*(size[0]*cos(a))+y*(size[1]*sin(a)))*cos(v), group, color))
          for v in (-1.50,-.94,-.43,.11,.57,1.02,1.50)])


def cord(points, radius, group, color, n=7):
    points = list(map(Vector,points))
    rows = []
    x = (points[1]-points[0]).orthogonal().normalized()
    for i,p in enumerate(points):
        z = (points[min(i+1,len(points)-1)]-points[max(i-1,0)]).normalized()
        y = z.cross(x).normalized()
        x = y.cross(z)
        r = radius[i] if isinstance(radius,list) else radius
        rows.append(orbit(n,lambda a: (p + (x*cos(a)+y*sin(a))*r, group, color)))
    strip(rows)


def piping(center, profile, group, color, n=32):
    rows = []
    for z,x,y,*trim in profile:
        rows.append(orbit(n,lambda a: ((center[0]+x*cos(a),center[1]+y*sin(a),center[2]+z),
                                       group,trim[0] if trim else color)))
    strip(rows)


def shirt_body():
    bottom = [(1,13,17,0,pelvis),(1.35,14.55,18.76,-.4,pelvis),(2.7,14.87,19.05,-.55,pelvis),
              (3.27,14.35,18.97,-.42,(pelvis,waist,.12)),(5.63,15.04,18.94,-.7,(pelvis,waist,.28)),
              (7,14.53,18.17,-.25,(pelvis,waist,.34)),(9.5,14.32,18.04,-.6,(pelvis,waist,.55)),
              (12,13.65,17.12,-.4,(pelvis,waist,.75)),(14,13.77,17.4,-.6,(pelvis,waist,.88)),
              (17.5,12.43,16.91,-.24,waist),(21,12.79,17.52,-.17,(waist,chest,.12)),
              (26,13.17,18.21,-.18,(waist,chest,.33))]
    upper = [(32,13.55,18.86,.22,(waist,chest,.68)),(35,13.96,19.26,.44,(waist,chest,.81)),
             (38,14.5,19.91,.62,(waist,chest,.9)),(41.7,14.42,20.31,.55,chest),
             (46,13.76,20.63,.18,chest),(49.6,12.42,20.43,-.22,chest),(52.4,10.62,17.81,-.51,chest)]
    collar = [(54.1,9.7,14.1,-.6,chest),(55.25,8.69,10.72,-.62,chest),
              (55.56,8.72,10.33,-.6,chest),(56.11,8.52,9.12,-.48,chest),(56.17,8.21,8.73,-.53,chest),
              (56.08,7.92,8.46,-.52,chest),(55.42,7.51,7.65,-.52,chest),(54.5,6.2,6.4,-.33,chest)]
    rows = []
    for z,d,w,dx,b in bottom+upper+collar:
        def point(a):
            c,s = cos(a),sin(a)
            fabric = .26*sin(6*a+z*.16)+.13*cos(9*a-z*.19)
            crease = .46*sin(.98*z+3*s)+.35*cos(.62*z-5*c+.7)
            fold = exp(-((z-11)/10)**2)
            volume = 1 + .024*fabric + .049*crease*fold
            front = max(0,c)
            v = z + fold*(1.25*s-.78*cos(3*a)) - max(0,min(1,(z-47)/8))*front**3*4.6
            x = dx + d*c*volume - .54*front**22*exp(-((z-43)/7)**2)
            co = mix(shirt,sheen,.21+.19*sin(.13*z-3)+.12*fabric)
            co = mix(co,panel,min(.61,abs(s)**8*.72+.16*(1-front)))
            if z<=32 and abs(s)>=.91:
                co = mix(panel,hem,.34) if abs(s)>=.98 else panel
            if 38<=z<=52.4 and abs(s)>=.7:
                co = mix(shirt,sheen,.46)
            if z <= 2.7:
                co = panel
            if z >= 55.25:
                co = lime if 56.11 <= z <= 56.17 else hem
            return (x,w*s*volume,v), b, shade(co,1+.11*crease*fold)
        ring = orbit(32,point)
        if rows:
            bridge(rows[-1],ring,(*range(5,11),*range(21,27)) if 32<z<=52.4 else ())
        rows.append(ring)
    faces.extend((tuple(rows[0]),tuple(rows[-1])))
    for side in (-1,1):
        collar_bone, yoke, upperarm = [5+(side>0)*len(links)+i for i in range(3)]
        armpit = rows[len(bottom):len(bottom)+len(upper)]
        def point_at(i,j):
            return armpit[i][side*j%32]
        inner = ([point_at(0,j) for j in range(5,11)] + [point_at(i,11) for i in range(6)] +
                 [point_at(6,j) for j in range(11,5,-1)] + [point_at(i,5) for i in range(6,0,-1)])
        for y,z,w,d,b,color in [
            (18.81,44.34,9.61,9.19,(chest,collar_bone,.64),shirt),
            (20.46,44.74,9.92,9.14,(collar_bone,yoke,.56),shirt),
            (22.82,45.68,9.82,9.08,yoke,mix(shirt,sheen,.2)),
            (25.33,46.82,9.32,8.76,(yoke,upperarm,.45),shirt),
            (28.59,47.58,8.55,8.22,(yoke,upperarm,.83),shirt),
            (30.72,47.87,8.31,8.01,upperarm,shirt),
            (31.08,47.91,8.37,8.11,upperarm,panel),
            (32.95,48,8.16,7.92,upperarm,panel),
            (33.01,48,8.18,7.91,upperarm,lime),
            (33.64,48,8.16,7.88,upperarm,lime),
            (33.82,48,8.13,7.84,upperarm,hem),
            (34.21,48,8.01,7.69,upperarm,hem),
            (34.02,48,6.4,6.16,upperarm,hem)]:
            def sleeve(q):
                a = -pi/4-q
                ridge = .22*cos(6*a-y*.25)+.13*sin(4*a+y*.73)
                height = .4*sin(a) if y>26 else .1*sin(a)
                tone = shade(color,.94+.06*sin(a)+.12*ridge)
                if y<30.8 and sin(a)>.84:
                    tone = mix(tone,sheen,.61)
                return ((d+ridge)*cos(a),side*(y+height),z+(w+ridge)*sin(a)), b, tone
            outer = orbit(24,sleeve)
            bridge(inner,outer)
            inner = outer
        faces.append(tuple(inner))

    def chest_mark(u,v):
        edges = []
        for row in armpit[3:5]:
            edge = vertices[row[int(u)]].lerp(vertices[row[int(u)+1]],u-int(u))
            edges.append(edge)
        return edges[0].lerp(edges[1],v)+Vector((.026,.013,0))
    cord([chest_mark(1.19,.31),chest_mark(1.72,.27),chest_mark(2.17,.96)],[.21,.51,.11],chest,white)
    cord([chest_mark(1.88,.25),chest_mark(2.24,.28),chest_mark(2.54,.75)],[.15,.42,.085],chest,lime)
    cord([(-13.19,-1.55,47.95),(-13.21,0,47.95),(-13.19,1.55,47.95)],.32,chest,lime)


def arm(side, start):
    upper, bend, lower, hand = range(start+2,start+6)
    rows = []
    for y,x,z,h,b in [(11.89,4.47,4.68,.12,upper),(13.2,5.89,6.12,.18,upper),(14,6.28,6.7,.21,upper),
                      (16.3,6.1,6.82,.47,upper),(19,5.94,6.52,.46,upper),(22.4,5.18,5.76,.37,(upper,bend,.035)),
                      (25,4.61,5.18,.28,(upper,bend,.22)),(27.4,4.16,4.41,.22,(upper,bend,.54)),
                      (29,4.17,4.15,.06,(upper,bend,.8)),(30.34,4.33,4.04,-.1,bend),
                      (31.7,4.24,4.08,.04,(bend,lower,.21)),(33.6,4.53,4.44,.27,(bend,lower,.49)),
                      (36,4.89,5.06,.26,(bend,lower,.83)),(38.5,4.86,5.17,.27,lower),(41.2,4.52,4.84,.27,lower),
                      (45.3,3.84,4.16,.12,lower),(48,3.23,3.64,0,lower),(52,2.98,3.34,0,lower),
                      (55,2.9,3.04,0,lower),(57.8,2.73,2.99,0,lower),(58.83,1.89,2.12,0,lower)]:
        def contour(a):
            delta = .26*cos(2*a-.74)*exp(-((y-19)/5)**2)+.22*cos(2*a+.56)*exp(-((y-37)/8)**2)
            return ((x+delta)*cos(a),side*(y+20),48+(z+delta)*sin(a)+h), b, shade(skin,(.89 if y<=14 else 1)+.02*delta)
        rows.append(orbit(16,contour))
    strip(rows)
    band_color = white if side>0 else hem
    rows = []
    for y,r,col in [(47.9,3.44,band_color),(48.06,4.46,band_color),(48.64,4.47,band_color),
                    (49.03,4.42,shirt),(49.74,4.37,shirt),(49.83,4.37,lime),(50.32,4.35,lime),
                    (50.38,4.33,band_color),(54.62,3.92,band_color),(55.07,3.85,band_color),(55.2,3.01,band_color)]:
        rows.append(orbit(20,lambda a: ([(r-.2)*cos(a),side*(20+y),48+r*sin(a)],lower,col)))
    strip(rows)
    def palm_point(x,y,z):
        return x,side*(77.315+y),48+z
    rows = []
    for y,x,z,dx,dz in [(-2.8,2.12,1.8,0,0),(-1.2,3.09,2.29,0,0),(1,3.54,2.47,0,0),
                        (3.8,3.97,2.5,.16,-.27),(6.6,4.46,2.22,.04,-.27),(8.5,4.59,2.06,.04,-.17),
                        (10.53,4.72,1.72,.06,0),(11.74,4.31,1.39,.31,-.23),(12.56,2.68,.71,.74,-.2)]:
        rows.append(orbit(16,lambda a: (palm_point(x*cos(a)+dx,y,z*sin(a)+dz),hand,skin)))
    strip(rows)
    oval(palm_point(2,5.3,-1.31),(1.95,3.39,1.52),hand,skin)
    for d,(x,y,z,l,m,r) in enumerate([(3.77,11.77,-.62,4.29,3.39,1),(1.2,12.27,.15,4.64,3.65,1.08),
                                       (-1.2,11.91,-.15,4.43,3.47,1.04),(-3.22,10.9,-.62,3.57,2.95,.89),
                                       (3.02,4.62,-2.08,3.86,4.06,1.38)]):
        a,b,c = range(start+13+3*d,start+16+3*d)
        rows = []
        for u,radius,group in [(-1.91,.74,hand),(-.58,1.01,(hand,a,.23)),(.1,1.08,(hand,a,.58)),
                               (1.22,1,a),(l-.91,.94,a),(l,1.02,(a,b,.5)),(l+.81,.92,b),
                               (l+m-.68,.85,b),(l+m,.89,(b,c,.5)),(l+m+.62,.79,c),
                               (l+1.61*m,.73,c),(l+1.77*m,.54,c),(l+1.82*m,.17,c)]:
            rows.append(orbit(8,lambda q: (palm_point(x+radius*r*cos(q),y+u,z+radius*r*sin(q)),group,skin)))
        strip(rows)


def legs():
    rows = []
    for z,d,w,dx in [(4.2,11.1,15.1,0),(2,12.6,16.92,-.3),(1,13.13,17.51,-.56),(-.7,14.26,18.91,-.8),
                     (-3.77,15.1,19.78,-1.44),(-6.81,15.44,19.8,-1.96),(-9.77,14.76,19.43,-1.89)]:
        def waistline(a):
            s,c = sin(a),cos(a)
            fold = 12+(s>0)*len(links)
            movement = .11 if z> -5 else .35 if z> -8 else .62
            b = (pelvis,fold,movement) if z< -2 and abs(s)>.15 else pelvis
            x = dx+d*c-.44*sin(4*a)*max(0,-z/10)
            return (x,w*s,z+.17*min(z+3,0)*abs(s)),b,shade(shorts,.81 if z>0 else 1)
        rows.append(orbit(40,waistline))
    strip(rows,False)
    faces.append(tuple(rows[0]))
    hip = rows[-1]
    gusset = [vertex((-16.65+29.52*i/12,0,-9.77-2.76*sin(pi*i/12)),pelvis,shorts) for i in range(1,12)]
    for side in (-1,1):
        start = 5+(side>0)*len(links)
        socket, fold, thigh, kneecap, calf = range(start+6,start+11)
        inner = [hip[side*j%40] for j in range(21)]+gusset
        for z,d,w,dx,b in [(-12.27,13.74,10.02,-1.23,(socket,fold,.89)),(-15.37,13.02,10.47,-.09,(fold,thigh,.47)),
                           (-19.4,12.47,10.23,.38,(fold,thigh,.82)),(-21.8,12.2,10.01,.64,thigh),
                           (-22.41,12.23,10.06,.74,thigh),(-23.81,12.23,10.22,.87,thigh),
                           (-24.02,12.26,10.27,.89,thigh),(-24.5,12.21,10.29,.9,thigh),
                           (-24.8,12.06,10.22,.9,thigh),(-24.75,8.5,7.22,.93,thigh)]:
            def contour(a):
                s,c = sin(a),cos(a)
                ridge = .34*cos(8*a+z*.22)+.29*sin(5*a-z*.46)
                wave = .28*cos(3*a+z*.25)+.21*sin(6*a)
                trim = 1.8*max(0,s)**12
                ink = shorts if s < .85 else sidepanel
                if z <= -22.41 and s>.44:
                    ink = lime if -24.51<z<=-24.02 else panel
                co = shade(ink,.98+.084*ridge)
                return (dx+(d+ridge)*c,side*(9.73+(w+ridge)*s),z+wave+trim),b,co
            ring = orbit(32,lambda a:contour(a-.39))
            bridge(inner,ring)
            inner = ring
        faces.append(tuple(inner))
        rows = []
        for u,d,w,dx,b in [(20.33,6.3,5.9,.27,thigh),(22.17,8.7,7.85,.45,thigh),(24,9.31,8.21,.54,thigh),
                           (27.5,8.67,7.52,.69,thigh),(31,7.95,7.21,.79,thigh),(34,7.46,6.67,.57,(thigh,kneecap,.05)),
                           (36,6.97,6.39,.32,(thigh,kneecap,.21)),(38.5,6.29,5.87,.11,(thigh,kneecap,.48)),
                           (40.5,6.06,5.69,.21,(thigh,kneecap,.75)),(42.572,6.2,5.73,.31,kneecap),
                           (44.76,6.12,5.56,.09,(kneecap,calf,.24)),(46.87,5.89,5.31,-.26,(kneecap,calf,.54)),
                           (49,6.21,5.34,-.61,(kneecap,calf,.84)),(51,6.74,5.52,-1.1,calf),
                           (54.46,7.32,6.27,-1.61,calf),(57.32,7.27,6.11,-1.52,calf),
                           (60,6.86,5.72,-1.22,calf),(63.83,5.86,4.77,-.94,calf),(66,5.42,4.35,-.92,calf)]:
            def leg(a):
                c,s = cos(a),sin(a)
                kneecap_bump = .74*max(0,c)**12*exp(-((u-42)/3)**2)
                swell = .65*sin(2*a)*exp(-((u-32)/5)**2)
                return (.53+dx+(d+swell)*c+kneecap_bump,side*(9.01+(w+swell)*s),-1.45-u),b,shade(skin,.89 if u<25 else 1)
            rows.append(orbit(20,leg))
        strip(rows)
        rows = []
        for u,d,w,dx,co in [(62,6.1,5.04,-1,white),(62.19,6.87,5.68,-1,white),(63.38,6.64,5.56,-1,white),
                            (63.45,6.61,5.54,-1,panel),(64.5,6.29,5.38,-.95,panel),(64.56,6.23,5.25,-.95,white),
                            (65.51,6.05,5.02,-.93,white),(65.57,6.02,4.98,-.91,shirt),(66.52,5.86,4.83,-.9,shirt),
                            (66.6,5.76,4.76,-.9,white),(70,4.73,4.14,-.85,white),(74,4.36,3.91,-.45,white),
                            (77,4.21,3.89,-.28,ice),(78,4.33,3.98,-.34,white),(80,4.26,3.87,-.25,white),
                            (84,4.21,3.87,0,white),(88,4.12,3.7,0,white)]:
            rows.append(orbit(20,lambda a: ((.53+dx+d*cos(a),side*(9.01+w*sin(a)),-1.45-u),calf,co)))
        strip(rows)
        shoe(side,start)


def shoe(side,start):
    sole, toe = start+11,start+12
    def at(x,y,z):
        return .53+x, side*(9.01+y), z-97.6847
    rows = []
    for z,x,d,w,co in [(0,5.69,11.74,5.44,rubber),(.27,5.8,13.66,6.18,rubber),
                       (.66,5.94,14.2,6.22,rubber),(1.02,6,14.31,6.37,rubber),
                       (1.07,6.07,14.46,6.45,ice),(1.73,6.13,14.54,6.41,white),
                       (2.87,6.19,14.64,6.29,white),(3.67,6.22,14.49,6.1,ice),
                       (4.09,6.24,14.48,6.06,nylon),(5.12,6.18,14.06,5.97,ice),
                       (6.84,5.61,12.84,5.81,ice),(7.95,4.11,11.13,5.68,white),
                       (8.58,3,10.02,5.39,white),(10.45,1.55,8.23,5.05,ice),
                       (12.1,.74,7.36,4.94,panel),(13.72,.54,6.69,4.79,hem),
                       (14.08,.48,6.42,4.78,white),(14.55,.49,6.21,4.76,white),
                       (14.38,.5,5.81,4.53,ice),(13.49,.55,4.7,3.83,navy),(11.47,0,3.21,2.66,navy)]:
        def ring(a):
            f,s = cos(a),sin(a)
            h = x+d*(abs(f)**.77 if f>0 else -abs(f)**.77)
            t = min(1,max(0,(h-11)/5))
            v = z + max(0,h-16)**2*.072+(max(0,z-10)*1.03)*(f**2-.69)
            width = abs(s)**.72*(1 if s>0 else -1)
            l = width*w*(1+.09*f-.16*exp(-((h-3)/4)**2))-.48*max(0,f)**2
            color = co
            if 4<=z<=12.1 and (h<-1 or (s>.32 and h<5-z*.2)):
                color = panel
            if 2.87<=z<=3.67 and h<-1:
                color = lime
            return at(h,l,v),(sole,toe,t),color
        rows.append(orbit(32,ring))
    strip(rows)
    for s in (-1,1):
        cord([at(-.35,s*4.97,4.38),at(3.3,s*4.67,7.24),at(5.83,s*4.48,10.49)],[.84,.79,.48],sole,shirt)
        cord([at(3.9,s*4.96,4.3),at(6.77,s*5.24,6.48),at(8.25,s*4.74,9.18)],[.61,.52,.33],sole,lime)
        cord([at(9.12,s*5.83,4.13),at(11.69,s*5.73,5.02),at(13.6,s*5.23,6.09)],.38,sole,nylon)
    cord([at(-7.38,0,4.17),at(-6.62,0,10.28),at(-6.12,0,14.42)],.94,sole,shirt)
    oval(at(6,0,11.51),(4.64,3.35,1.9),sole,nylon,14,up=(.72,0,1))
    for j in range(5):
        x, z = 5.54+j*1.36,14.4-j*1.32
        cord([at(x,-2.97,z-1.51),at(x+.33,-1.62,z-.41),at(x+.58,0,z),at(x+.92,1.76,z-.55),
              at(x+1.02,2.98,z-1.8)],.31,sole,white)


def face():
    rows = []
    for z,d,w,dx in [(3,6.23,6.87,.33),(6,6.1,6.43,.3),(9,5.84,5.69,0),(11,5.84,5.57,-.41),
                     (14,6.14,5.72,-.58),(18,6.53,6.59,-.73)]:
        b = (chest,neck,z/10) if z<=9 else (neck,head,(z-10)/10)
        rows.append(orbit(24,lambda a: ((dx+d*cos(a),w*sin(a),48+z),b,shade(skin,.91))))
    strip(rows)

    rows = []
    for z,d,w,dx in [(-11.17,1.27,1.79,6.22),(-10.63,3.85,3.29,5.05),(-9.54,5.74,4.76,3.58),
                     (-8.08,7.16,5.82,2.18),(-6.17,8.54,6.74,.99),(-4.12,9.18,7.29,.44),
                     (-2.31,9.49,7.66,.29),(-1.17,9.74,7.77,.17),(0,9.76,7.71,.02),
                     (1.26,9.99,7.79,.12),(2.28,10.12,7.91,.14),(4.72,9.86,7.91,0),
                     (7.18,9.14,7.51,-.12),(9.24,7.82,6.83,-.21),(11.05,4.53,4.3,-.39),
                     (11.81,1.16,1.52,-.46)]:
        def profile(a):
            c,s = cos(a),sin(a)
            y = w*s
            brow = exp(-((abs(y)-3)/2.26)**2)*max(c,0)
            eye = -.47*exp(-(z/.84)**2)+.29*exp(-((z-1.46)/.73)**2)
            cheeks = .47*max(c,0)*exp(-((abs(y)-4)/1.91)**2-((z+2.34)/1.45)**2)
            co = shade(skin,1+.019*c-.106*max(0,-z-6)/5+.09*min(0,brow*eye))
            return (dx+d*c+brow*eye+cheeks,y,70+z+max(0,-z-5)*.51*(1-c)),head,co
        rows.append(orbit(36,profile))
    strip(rows)
    def h(x,y,z):
        return x,y,z+70
    for s in (-1,1):
        oval(h(-.39,s*7.65,-1.42),(1.51,1.13,2.93),head,skin)
        oval(h(-.04,s*8.51,-1.4),(.92,.38,1.85),head,shadow)
        oval(h(.55,s*8.58,-1.86),(.49,.35,.86),head,skin)
        normal = Vector((1,s*.45,0)).normalized()
        center = Vector(h(8.52,s*3.14,-.06))
        oval(center,(.58,1.59,.66),head,white,14,normal)
        pupil = center+normal*.46+Vector((0,-s*.15,.04))
        oval(pupil,(.21,.66,.69),head,hair,12,normal)
        oval(pupil+normal*.16,(.13,.45,.46),head,navy,10,normal)
        oval(pupil+normal*.29+Vector((0,-.14,.17)),(.075,.149,.15),head,white,8,normal)
        cord([h(9.44,s*1.62,-.23),h(9.33,s*2.51,.42),h(8.64,s*3.76,.56),h(7.91,s*4.86,.29)],
             [.09,.174,.18,.069],head,hair)
        cord([h(10.13,s*1.44,1.23),h(9.97,s*2.43,1.51),h(9.13,s*4.21,1.97),h(7.46,s*5.94,1.52)],
             [.28,.43,.38,.11],head,hair,9)
        oval(h(10.05,s*1,-3.31),(.94,.74,.63),head,skin)
        oval(h(10.58,s*.91,-3.69),(.25,.54,.19),head,shadow)
    rows = []
    for z,d,w,x in [(-3.89,.29,.53,10.08),(-3.63,.94,1.03,10.59),(-3.12,1.32,1.18,10.83),
                    (-2.57,1.28,1.05,10.73),(-1.52,.93,.82,10.25),(1.66,.59,.85,9.84)]:
        rows.append(orbit(16,lambda a:(h(x+d*cos(a),w*sin(a),z),head,skin)))
    strip(rows)
    oval(h(9.29,0,-6.12),(.44,1.69,.41),head,shade(skin,.88),16)
    cord([h(9.11,-2.51,-5.83),h(9.42,-1.2,-5.75),h(9.61,0,-5.8),h(9.42,1.2,-5.75),h(9.11,2.51,-5.75)],
         [.09,.16,.19,.16,.09],head,lip,8)

    rows = []
    for z,d,w,x in [(-6.3,2.77,4.01,-5.92),(-4.89,4.09,6.04,-5.81),(-1.23,5.38,7.76,-5.24),
                    (1.02,7.27,8.21,-3.61),(3.29,10.36,8.63,-.48),(7.46,9.99,8.43,-.64),
                    (9.72,8.91,7.96,-.69),(12.28,6.27,6.14,-.78),(13.26,2.23,1.94,-.68)]:
        rows.append(orbit(28,lambda a: (h(x+d*cos(a),w*sin(a),z+.19*sin(a*5)),head,hair)))
    strip(rows)
    for j in range(-4,5):
        t = j/4
        lift = 1.55-2.5*t*t+.31*cos(j*4)
        path = [h(-8.82+2*t*t,t*3.3,7.17),h(-5.8,t*5.42,10.24+lift*.26),h(.9,t*6.46,11.58+lift),
                h(5.18,t*6.77+1.41,11.95+lift),h(8.99-2.74*t*t,t*5.99+2.26,10.42+lift),
                h(8.82-2.76*t*t,t*5.96+2.53,7.71)]
        cord(path,[.62,2.1,2.16,2.15,1.57,.51],head,mix(hair,hairlight,.4+.32*cos(j*3)),12)
        cord([Vector(p)+Vector((0,0,dy)) for p,dy in zip(path[1:5],[1.99,2.07,2.08,1.31])],
             [.08,.23,.26,.04],head,hairlight)
    piping((-.43,0,70),[(3.02,10.46,8.68),(3.29,10.92,9.01),(3.89,10.98,9.11),
                         (3.97,11,9.11,shirt),(4.48,11.1,9.19,shirt),(4.55,11.09,9.19),
                         (6.93,11.02,9.12),(7.21,10.72,8.82)],head,band)


def export():
    used = sorted({i for polygon in faces for i in polygon})
    ids = {i:j for j,i in enumerate(used)}
    mesh = bpy.data.meshes.new("Match kit")
    mesh.from_pydata([(vertices[i].x,-vertices[i].y,vertices[i].z) for i in used], [],
                     [[ids[i] for i in polygon] for polygon in faces])
    assert not mesh.validate()
    bm = bmesh.new()
    bm.from_mesh(mesh)
    assert all(e.is_manifold for e in bm.edges)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    mesh.polygons.foreach_set("use_smooth",[True]*len(mesh.polygons))
    player = bpy.data.objects.new("Baseline",mesh)
    scene.collection.objects.link(player)
    groups = [player.vertex_groups.new(name=name) for name in bones]
    for j,i in enumerate(used):
        a,b,t = weights[i]
        if t<1:
            groups[a].add([j],1-t,"REPLACE")
        if t>0:
            groups[b].add([j],t,"REPLACE")
    for index,name in enumerate(["Home","Away"]):
        layer = mesh.color_attributes.new(name=name,type="BYTE_COLOR",domain="POINT")
        for j,i in enumerate(used):
            layer.data[j].color_srgb = [v/255 for v in colors[i][index*3:index*3+3]]+[1]
    material = bpy.data.materials.new("Player kit")
    tree = material.node_tree
    tree.nodes.get("Principled BSDF").inputs["Roughness"].default_value = .83
    pigment_node = tree.nodes.new("ShaderNodeVertexColor")
    pigment_node.layer_name = "Home"
    tree.links.new(pigment_node.outputs["Color"],tree.nodes.get("Principled BSDF").inputs["Base Color"])
    mesh.materials.append(material)

    blends = {}
    bind = bytearray()
    for v in mesh.vertices:
        passes = [(g.group,g.weight) for g in v.groups]
        assert abs(sum(w for _,w in passes)-1)<.001 and 1<=len(passes)<=2
        a = passes[0][0]
        b,t = passes[1] if len(passes)==2 else (a,0)
        index = blends.setdefault((a,b,round(t*65535)),len(blends))
        bind.extend(struct.pack("<4f",v.co.x,-v.co.y,v.co.z,index))
    mesh.calc_loop_triangles()
    dest = project / "Content/Player/Athlete.skin"
    dest.parent.mkdir(exist_ok=True, parents=True)
    with dest.open("wb") as f:
        f.write(struct.pack("<4sIII",b"SKN1",len(blends),len(mesh.vertices),len(mesh.loop_triangles)*3))
        for a,b,t in blends:
            f.write(struct.pack("<BBH",a,b,t))
        f.write(bind)
        for layer in mesh.color_attributes:
            for v in layer.data:
                f.write(bytes([round(255*c) for c in reversed(v.color[:3])]+[184]))
        for tri in mesh.loop_triangles:
            f.write(struct.pack("<3H",*tri.vertices))
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "Athlete.blend"))
    print(f"{len(mesh.vertices)} vertices, {len(mesh.loop_triangles)} triangles, {len(blends)} transforms to {dest}")


shirt_body()
for s in (-1,1):
    arm(s,5+(s>0)*len(links))
legs()
face()
export()
