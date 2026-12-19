#!/usr/bin/env python3
"""Draws the touch button pictures (android/app/src/main/assets/touch/touch_*.png).

One style for all of them: a clean ring, a soft dark disc, a white symbol made of round strokes.
Run:  python3 scripts/make_touch_icons.py [output folder]
Needs Pillow. Everything is drawn at 4x and scaled down for smooth edges.
"""
import math, os, sys
from PIL import Image, ImageDraw

S = 4                 # supersampling
N = 250               # picture size
C = N / 2
W = (255, 255, 255, 255)


class Pic:
    def __init__(self, size=N):
        self.size = size
        self.im = Image.new("RGBA", (size * S, size * S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)
        self.k = size / N * S

    def p(self, x, y):
        return (C * self.k + x * self.k, C * self.k + y * self.k)

    def disc(self, x, y, r, fill=W):
        a = self.p(x - r, y - r); b = self.p(x + r, y + r)
        self.d.ellipse([a, b], fill=fill)

    def ring(self, x, y, r, w, fill=W):
        a = self.p(x - r, y - r); b = self.p(x + r, y + r)
        self.d.ellipse([a, b], outline=fill, width=max(1, round(w * self.k)))

    def line(self, pts, w, fill=W):
        pp = [self.p(*q) for q in pts]
        self.d.line(pp, fill=fill, width=round(w * self.k), joint="curve")
        for q in (pts[0], pts[-1]):
            self.disc(q[0], q[1], w / 2, fill)
        for q in pts[1:-1]:
            self.disc(q[0], q[1], w / 2, fill)

    def arc(self, x, y, r, a0, a1, w, fill=W):
        pts = []
        steps = max(8, int(abs(a1 - a0) / 3))
        for i in range(steps + 1):
            a = math.radians(a0 + (a1 - a0) * i / steps)
            pts.append((x + r * math.cos(a), y + r * math.sin(a)))
        self.line(pts, w, fill)
        return pts

    def poly(self, pts, fill=W):
        self.d.polygon([self.p(*q) for q in pts], fill=fill)

    def rrect(self, x0, y0, x1, y1, r, fill=W):
        a = self.p(x0, y0); b = self.p(x1, y1)
        self.d.rounded_rectangle([a, b], radius=r * self.k, fill=fill)

    def hole(self, draw_fn):
        """Cuts the shape drawn by draw_fn out of what is already there."""
        mask = Image.new("L", self.im.size, 0)
        saved = (self.im, self.d)
        self.im, self.d = Image.new("RGBA", self.im.size, (0, 0, 0, 0)), None
        self.d = ImageDraw.Draw(self.im)
        draw_fn(self)
        m = self.im.split()[3]
        self.im, self.d = saved
        self.d = ImageDraw.Draw(self.im)
        a = self.im.split()[3]
        a = Image.composite(Image.new("L", a.size, 0), a, m)
        self.im.putalpha(a)

    def save(self, path):
        out = self.im.resize((self.size, self.size), Image.LANCZOS)
        out.save(path, optimize=True)


def base():
    """Soft dark disc and the ring every button shares."""
    p = Pic()
    p.disc(0, 0, 118, (0, 0, 0, 90))
    p.ring(0, 0, 116, 7)
    return p


def chevron(p, cx, cy, dx, dy, w, size):
    """A chevron pointing along (dx, dy)."""
    n = math.hypot(dx, dy); dx, dy = dx / n, dy / n
    px, py = -dy, dx
    tip = (cx + dx * size * .5, cy + dy * size * .5)
    a = (cx - dx * size * .5 + px * size * .75, cy - dy * size * .5 + py * size * .75)
    b = (cx - dx * size * .5 - px * size * .75, cy - dy * size * .5 - py * size * .75)
    p.line([a, tip, b], w)


def shoot():
    p = base()
    p.ring(0, 0, 30, 9)
    for a in (0, 90, 180, 270):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        p.line([(c * 44, s * 44), (c * 74, s * 74)], 9)
    p.disc(0, 0, 8)
    return p


def use():
    p = base()
    # a player reaching out and pressing a switch
    person(p, (-34, -48), [(-34, -30), (-34, 10)],
           [[(-34, -28), (-10, -26), (14, -26)],                  # arm out to the switch
            [(-34, -28), (-46, -6), (-46, 14)],                   # other arm down
            [(-34, 10), (-44, 34), (-46, 60)], [(-34, 10), (-22, 34), (-20, 60)]],
           0, 0)
    p.rrect(32, -54, 72, 6, 9)                                    # switch plate
    p.hole(lambda q: q.disc(52, -24, 11))
    p.disc(52, -24, 5)
    dashes(p, [((40, -66), (36, -78)), ((52, -68), (52, -82)), ((64, -66), (68, -78))])
    return p


def reload_():
    p = base()
    p.arc(0, 0, 56, -30, 235, 12)
    # arrow head at the end of the arc, pointing along the circle (towards the gap)
    a = math.radians(235)
    tx, ty = 56 * math.cos(a), 56 * math.sin(a)
    dx, dy = -math.sin(a), math.cos(a)          # tangent for increasing angle
    nx, ny = -dy, dx
    p.poly([(tx + dx * 30, ty + dy * 30), (tx + nx * 22, ty + ny * 22), (tx - nx * 22, ty - ny * 22)])
    # cartridge inside
    p.rrect(-12, -6, 12, 36, 9)
    p.poly([(-12, -4), (0, -34), (12, -4)])
    return p


def person(p, head, torso, limbs, ox=0, oy=0, sc=1.0, face=1):
    """The one player pictogram every person button uses: a soldier with a helmet, a solid torso and thick limbs.
    face: 1 looks to the right, -1 to the left."""
    def T(q): return (q[0] * sc + ox, q[1] * sc + oy)
    hx, hy = head[0] * sc + ox, head[1] * sc + oy
    p.disc(hx, hy + 3, 11)                                   # face
    dome = [(hx + 16 * math.cos(math.radians(a)), hy - 2 + 16 * math.sin(math.radians(a))) for a in range(180, 361, 12)]
    p.poly(dome)                                             # helmet dome
    p.rrect(hx - 17 + (4 if face < 0 else 0) * 0, hy - 5, hx + 17, hy + 1, 3)   # brim
    p.rrect(hx - 15 * (1 if face > 0 else 0) - (0 if face > 0 else 20), hy - 5, hx + (22 if face > 0 else 15), hy + 1, 3)
    p.line([T(q) for q in torso], 21)
    for limb in limbs:
        p.line([T(q) for q in limb], 13)


def dashes(p, items, w=7):
    for a, b in items:
        p.line([a, b], w)


def jump():
    p = base()
    person(p, (0, -50), [(0, -32), (0, 6)],
           [[(-3, -30), (-24, -46), (-36, -66)], [(3, -30), (24, -46), (36, -66)],        # arms up
            [(-3, 6), (-20, 26), (-12, 48)], [(3, 6), (20, 26), (12, 48)]],                # legs tucked
           0, -4)
    dashes(p, [((x, 64), (x, 78)) for x in (-18, 0, 18)])                                    # push-off marks below
    return p


def duck():
    p = base()
    # a clear squat, facing right: hips low, knees forward, arms out for balance
    person(p, (6, -40), [(2, -22), (-16, 18)],
           [[(2, -20), (24, -10), (44, -16)],                      # arm
            [(-16, 18), (26, 16), (24, 50)], [(24, 50), (42, 50)]],  # thigh, shin, foot
           -14, 8, 1.3)
    dashes(p, [((x, -88), (x, -72)) for x in (-20, 0, 20)])       # pressing down marks above
    return p


def run():
    p = base()
    person(p, (24, -48), [(18, -30), (-2, 8)],
           [[(16, -26), (40, -10), (58, -22)], [(12, -24), (-6, -22), (-20, -6)],           # arms
            [(-2, 8), (26, 24), (22, 56)], [(-2, 8), (-24, 28), (-48, 34)]],                # legs
           0, -2)
    dashes(p, [((-92, y), (-92 + ln, y)) for y, ln in ((-22, 30), (2, 38), (26, 30))])      # speed lines behind
    return p


def lean(sign):
    p = base()
    ang = math.radians(22 * sign)
    cx, cy = 0, 14                                       # the body tilts about the hip
    def R(q):
        x, y = q[0] - cx, q[1] - cy
        return (cx + x * math.cos(ang) - y * math.sin(ang), cy + x * math.sin(ang) + y * math.cos(ang))
    head = R((0, -52))
    upper = [R((0, -34)), R((0, 14))]
    arms = [[R((-4, -32)), R((-22, -6)), R((-24, 12))], [R((4, -32)), R((22, -6)), R((24, 12))]]
    legs = [[(0, 14), (-12, 36), (-14, 60)], [(0, 14), (12, 36), (14, 60)]]
    person(p, head, upper, arms + legs, 0, -6)
    dashes(p, [((sign * x0, y), (sign * (x0 + ln), y)) for y, x0, ln in ((-30, 66, 16), (-6, 70, 16), (18, 66, 16))])
    return p


def grenade():
    p = base()
    p.disc(0, 18, 38)                                         # body
    p.rrect(-13, -28, 13, -8, 5)                              # neck
    p.line([(10, -24), (44, -34), (50, -10)], 9)              # lever
    p.ring(-26, -34, 13, 7)                                   # pin ring
    p.line([(-14, -26), (-6, -22)], 7)
    # body segments cut out
    def cut(q):
        for y in (4, 20, 36):
            q.line([(-30, y), (30, y)], 4, (255, 255, 255, 255))
    p.hole(cut)
    return p


def weap(sign):
    p = base()
    chevron(p, sign * 4, 0, sign, 0, 16, 56)
    return p


def menu():
    p = base()
    for y in (-30, 0, 30):
        p.line([(-38, y), (38, y)], 13)
    return p


def score():
    p = base()
    # a leaderboard: a frame with three rows (dot and bar)
    p.rrect(-56, -50, 56, 54, 16)
    p.hole(lambda q: q.rrect(-46, -40, 46, 44, 8))
    for y, ln in ((-20, 34), (2, 26), (24, 18)):
        p.disc(-28, y, 6)
        p.line([(-12, y), (-12 + ln, y)], 8)
    return p


def chat():
    p = base()
    p.rrect(-58, -48, 58, 26, 22)
    p.poly([(-30, 20), (-34, 58), (8, 20)])
    p.hole(lambda q: [q.disc(x, -11, 8) for x in (-26, 0, 26)])
    return p


def zoom():
    p = base()
    for sx in (-1, 1):
        p.rrect(sx * 28 - 17, -44, sx * 28 + 17, -10, 8)    # eyepieces
        p.disc(sx * 28, 18, 29)                              # lenses
    p.rrect(-14, -4, 14, 24, 6)                              # bridge
    p.hole(lambda q: [q.disc(sx * 28, 18, 15) for sx in (-1, 1)])
    return p


def kick():
    p = base()
    # the same pictogram as the other person buttons: one leg swings forward, impact marks at the foot
    person(p, (-16, -50), [(-14, -32), (-14, 8)],
           [[(-12, -30), (10, -20), (24, -34)], [(-16, -30), (-34, -20), (-44, -2)],      # arms
            [(-14, 8), (-20, 34), (-20, 60)],                                             # standing leg
            [(-14, 8), (18, 4), (52, -10)]],                                              # kicking leg
           0, 0)
    for ang in (-35, 5, 45):
        c, s_ = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        p.line([(68 + c * 6, -12 + s_ * 6), (68 + c * 24, -12 + s_ * 24)], 7)
    dashes(p, [((-92, y), (-92 + ln, y)) for y, ln in ((10, 26), (32, 34), (54, 26))])
    return p


def save():
    p = base()
    p.rrect(-48, -48, 48, 48, 12)
    p.hole(lambda q: [q.rrect(-30, -46, 26, -18, 3), q.rrect(-30, 6, 30, 36, 4)])
    p.rrect(-22, -36, 14, -22, 2)                           # shutter
    p.line([(0, -6), (0, 22)], 0.1)                         # (kept simple)
    return p


def load():
    p = base()
    p.poly([(-52, -34), (-14, -34), (-4, -22), (52, -22), (52, 46), (-52, 46)])
    p.hole(lambda q: [q.poly([(0, 4), (-18, 24), (-7, 24), (-7, 40), (7, 40), (7, 24), (18, 24)])])
    return p


def analog_bg():
    p = Pic(320)
    p.k = 320 / N * S
    p.disc(0, 0, 150, (0, 0, 0, 80))
    p.ring(0, 0, 146, 5, (255, 255, 255, 190))
    for a in (0, 90, 180, 270):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        nx, ny = -s, c
        tip = (c * 124, s * 124)
        base_ = (c * 104, s * 104)
        p.poly([tip, (base_[0] + nx * 11, base_[1] + ny * 11), (base_[0] - nx * 11, base_[1] - ny * 11)], (255, 255, 255, 170))
    return p


def analog():
    p = Pic(160)
    p.k = 160 / N * S
    p.disc(0, 0, 118, (255, 255, 255, 235))
    p.ring(0, 0, 84, 7, (0, 0, 0, 60))
    p.disc(0, 0, 40, (0, 0, 0, 38))
    return p


ICONS = {
    "shoot": shoot, "jump": jump, "tduck": duck, "use": use, "reload": reload_, "run": run,
    "lean_l": lambda: lean(-1), "lean_r": lambda: lean(1), "grenade": grenade,
    "prev_weap": lambda: weap(-1), "next_weap": lambda: weap(1), "menu": menu, "score": score,
    "chat": chat, "zoom": zoom, "kick": kick, "save": save, "load": load,
    "analog": analog, "analog_bg": analog_bg,
}

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "android", "app", "src", "main", "assets", "touch")
    os.makedirs(out, exist_ok=True)
    for name, fn in ICONS.items():
        fn().save(os.path.join(out, "touch_%s.png" % name))
    print("wrote", len(ICONS), "pictures to", out)
