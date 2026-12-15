from pathlib import Path
from math import sqrt
import trimesh
from manifold3d import CrossSection, Manifold as M

root = Path(__file__).resolve().parent
depth = 3.4
floor = 1.6

def solid(w, h, z, t, radius=0):
    if not radius:
        return M.cube((w, h, t)).translate((-w / 2, -h / 2, z))
    corner = M.cylinder(t, radius, quality=48)
    return M.batch_hull([corner.translate((i * (w / 2 - radius), j * (h / 2 - radius), z)) for i in (-1, 1) for j in (-1, 1)])

def inset(roof):
    roof += solid(48.6, 28.4, -depth-floor, depth+floor-2, 3.8)
    roof -= solid(45.1, 24.9, -depth, depth+1, 2.25)
    roof -= solid(22, 19, -7, 9, 1)
    return roof

def rounded(w, h, d, r):
    ball = M.sphere(r, quality=32)
    return M.batch_hull([ball.translate((i*(w/2-r), j*(h/2-r), k*(d/2-r))) for i in (-1,1) for j in (-1,1) for k in (-1,1)])

def enclosure():
    body = rounded(86,60,86,4.6).translate((0,2,43))
    body -= solid(100,20,-5,100).translate((0,34,0))
    body -= rounded(81,57,81,2.6).translate((0,3,43))
    body -= solid(73.6,10,6.2,73.6).translate((0,-27,0))
    body -= rounded(26,16,14,1).translate((32,20,35))
    body = inset(body.translate((16,-1.5,-86))).translate((-16,1.5,86))
    for i in range(10):
        body -= solid(1.65,17,80,10,.81).translate((9.8+i*2.95,9,0))
    for x in (-36,36):
        for z in (7,79):
            lug = solid(11.6,8,z-5.8,11.6).translate((x,20,0))
            lug -= M.cylinder(4.5,3.36,quality=6).rotate((-90,0,0)).translate((x,15,z))
            lug -= M.cylinder(11,1.7,quality=48).rotate((-90,0,0)).translate((x,15,z))
            body += lug
    for i in range(8):
        body += rounded(1.1,2.2,32,.5).translate((42.95,9-i*4,25))
    return body

width, length, stack = 11.3, 28, 4.6
usb_width = 9
seat, mid, stop_h = 7, 35, 22.8
edge = 43.1
left = edge - length
half = width/2 + .2
top = seat + stack
bolts = [mid-10.2, mid+10.2]

def block(x,y,z,w,h,d):
    return M.cube((w,h,d)).translate((x,y,z))

def rect(x,y,z,w,h,d,r=0):
    return solid(w,h,z,d,r).translate((x,y,0))

def hole(x,y,z,r,d,n=48):
    return M.cylinder(d,r,quality=n).translate((x,y,z))

def write(name,part,centered=False):
    mesh = part.to_mesh()
    t = trimesh.Trimesh(mesh.vert_properties[:,:3],mesh.tri_verts)
    assert t.is_volume and len(part.decompose())==1, name
    t.apply_translation((0,0,-t.bounds[0,2]) if centered else -t.bounds[0])
    t.export(root/(name+'.stl'))
    print(name,t.extents.round(2),round(t.volume/1000,1))

def mount():
    m = rect(25.25,mid,3,29.5,2*half+3.6,5.55,1.3)
    m -= block(left-.15,mid-half,seat,32,2*half,5)
    m -= rect((left+40)/2,mid,4,40-left,10,4,.4)
    m += block(39.8,mid-half,3,2.7,2*half,seat-3)
    for y in bolts:
        m += rect(36,y,3,8,8,6.2,1.3)
    return m

def backplate():
    p = rect(0,43,0,85,85,4,4.1)+mount()
    for x in [-36,36]:
        for y in [7,79]:
            p -= hole(x,y,-1,1.75,7)
    for i in range(12):
        p -= rect(-23+4.2*i,62,-1,2.2,19,7,1.09)
    for y in bolts:
        p -= hole(36,y,-1,1.75,13)
        p -= hole(36,y,-1,5.85/sqrt(3),3.75,6)
    return p

def bridge():
    b = rect(36,mid,9.2,7.8,28.2,6.3,1.35)
    b -= rect(36,mid,8,10,12.4,top+.4-8)
    b -= block(31,mid-6.2,9,4.4,12.4,8)
    b += rect(37.8,mid,top,3.8,4.6,.6,.45)
    for y in bolts:
        b -= hole(36,y,8,1.75,10)
        b -= hole(36,y,12.4,3.2,5)
    return b

def side(m,s):
    return m.transform([[0,0,-s,43*s],[0,1,0,stop_h],[1,0,0,0]])

def key():
    k = rect(33.2,0,-2.8,34.4,11,2.8,3)
    k += rect(28.5,0,-.5,6,6,10.5,.75)
    return k-rect(42,0,-4,9.5,3.5,6,1.74)

def housing():
    h = enclosure().translate((0,-28,0)).rotate((-90,0,0))
    h += block(40.5,27.8,4,2.5,14.4,12.2)
    h -= block(39.9,mid-half-.2,3,5,2*half+.4,seat+1.8-3)
    h -= rect(42,mid,seat,5,usb_width+1,top+.5-seat)
    boss = rect(42,0,2,9.8,10,4.1,1)
    nut = M.cylinder(2.85,5.9/sqrt(3),quality=6).rotate((0,0,30)).translate((42,0,2.25))
    nut += rect(42,3.5,2.25,5.9,7,2.85)
    for s in [-1,1]:
        h -= side(block(12,-5.85,-1,42,11.7,1),s)
        h += side(boss,s)
        h -= side(nut+hole(42,0,-1,1.75,9),s)
        h -= side(rect(28.5,0,-1,12.6,6.6,5,.9),s)
    return h

pitch = 2.54
rows = [(-3*pitch, 4), (3*pitch, 5)]
base = 1.0
pocket = 2.6
skin = 0.8
height = base + pocket + skin

def plate(z, thickness):
    corner = M.cylinder(thickness, 2, quality=48)
    return M.batch_hull([corner.translate((i*20.3, j*10.2, z)) for i in (-1, 1) for j in (-1, 1)])

def holes(part):
    for x, count in rows:
        for i in range(count):
            part -= M.cylinder(7, .65, quality=32).translate((x, (i-3)*pitch, -1))
    return part

def cover():
    part = holes(plate(base, height-base))
    for x, count in rows:
        part -= M.cube((pitch+.4, count*pitch+.4, pocket+.1), True).translate((x, (count-7)*pitch/2, base+(pocket-.1)/2))

    return part

pcb = 1.5
opening = 19
front = 10.34
pcb_depth = 3.76
centre = front - opening/2 + pcb/2
clearance = .25
reach = round(pcb_depth + 2.2, 1)

def inlay():
    part = holes(plate(0,base))
    a = pcb/2 + clearance
    profile = [(a,-.2),(a,reach-.55),(a+.55,reach),(a+1.9,reach),
               (a+2.2,reach-.3),(a+2.2,1.3),(a+3.3,.2),(a+3.3,-.2)]
    jaw = CrossSection([profile[::-1]]).extrude(5)
    return part + jaw.transform([[0,0,1,-1],[-1,0,0,centre],[0,-1,0,0]])

shift = 6.5
spacing = 17.78
nut_width = 5.9
nut_height = 2.85
slot_top = .45
boss_top = slot_top + 1.5
boss_width = nut_width + 2.4

def pair(part):
    return part + part.rotate((0,0,180))

def dock_part(part):
    relief = block(10.75, -shift-boss_width/2-.25, -1, 13, boss_width+.5, boss_top+1.25)
    return part - pair(relief)

def cap():
    return dock_part(cover()) - pair(hole(spacing,-shift,0,1.7,6))

def shell():
    z = slot_top - nut_height
    boss = block(11, -shift-boss_width/2, z-.8, 12, boss_width, boss_top-z+.8)
    stop = hole(spacing-.15, -shift, z, nut_width/sqrt(3), nut_height, 6)
    slot = block(9, -shift-nut_width/2, z, spacing-9, nut_width, nut_height)
    screw = hole(spacing, -shift, -5, 1.7, 10)
    def place(part):
        return pair(part).translate((-16,1.5-28,86-depth)).rotate((-90,0,0))
    return housing() + place(boss) - place(slot + stop + screw)


if __name__ == '__main__':
    write('base-pcb',dock_part(inlay()).rotate((180,0,0)),True)
    write('cap-socket',cap().rotate((180,0,0)),True)
    write('shell',shell())
    write('backplate',backplate())
    write('usb-clamp',bridge().rotate((180,0,0)))
    write('side-stop',key())
