"""特效系统：粒子、字母碎片、冲击波圆环、激光、浮动文字、震屏、星空背景。"""
import math, random
import pygame
from . import config as C

rnd = random.uniform


def glow_circle(surf, color, pos, r, layers=3):
    """用叠加(ADD)混合画出发光圆点。"""
    x, y = int(pos[0]), int(pos[1])
    for i in range(layers, 0, -1):
        rr = int(r * (1 + i * 0.9))
        s = pygame.Surface((rr * 2 + 2, rr * 2 + 2), pygame.SRCALPHA)
        a = int(90 / i)
        pygame.draw.circle(s, (*color, a), (rr + 1, rr + 1), rr)
        surf.blit(s, (x - rr - 1, y - rr - 1), special_flags=pygame.BLEND_RGB_ADD)
    pygame.draw.circle(surf, color, (x, y), max(1, int(r)))


def glow_text(surf, font, text, color, center, glow=True):
    """带光晕的文字：先把文字放大模糊两次叠加，再画本体。"""
    img = font.render(text, True, color)
    if glow:
        # 光晕：把文字放大几档、降低透明度后按普通 alpha 混合叠上去（ADD 混合会把透明像素的底色糊成色块）
        w, h = img.get_size()
        for k, a in ((1.35, 45), (1.18, 70), (1.08, 110)):
            g = pygame.transform.smoothscale(img, (int(w * k) + 6, int(h * k) + 6))
            g.set_alpha(a)
            surf.blit(g, g.get_rect(center=center))
    surf.blit(img, img.get_rect(center=center))
    return img.get_rect(center=center)


class FX:
    def __init__(self, fonts):
        self.fonts = fonts
        self.particles, self.rings, self.beams, self.floats = [], [], [], []
        self.shake = 0.0
        self.flash = 0.0
        self.stars = [(random.random(), random.random(), rnd(0.2, 1), rnd(0, 6.28)) for _ in range(160)]
        self._bg = self._make_bg()

    def _make_bg(self):
        s = pygame.Surface((C.WIDTH, C.HEIGHT))
        for y in range(C.HEIGHT):
            t = y / C.HEIGHT
            c = [int(C.BG_TOP[i] + (C.BG_BOTTOM[i] - C.BG_TOP[i]) * t) for i in range(3)]
            pygame.draw.line(s, c, (0, y), (C.WIDTH, y))
        return s

    # ---- 触发 ----
    def burst(self, x, y, color, n=40, power=1.0):
        for _ in range(n):
            a = rnd(0, 6.283); s = rnd(60, 420) * power
            self.particles.append({"x": x, "y": y, "vx": math.cos(a) * s, "vy": math.sin(a) * s - 80, "life": 1.0,
                                   "decay": rnd(0.8, 1.8), "size": rnd(1.5, 4.5), "color": color, "g": 380, "spark": random.random() < 0.3})

    def letters(self, x, y, word, color):
        n = len(word)
        for i, ch in enumerate(word):
            a = rnd(-2.8, -0.3); s = rnd(120, 320)
            self.particles.append({"x": x + (i - n / 2) * 16, "y": y, "vx": math.cos(a) * s, "vy": math.sin(a) * s, "life": 1.0,
                                   "decay": rnd(0.6, 1.0), "size": 22, "color": color, "g": 600, "ch": ch, "rot": rnd(0, 360), "vr": rnd(-400, 400)})

    def ring(self, x, y, color, maxr=140):
        self.rings.append({"x": x, "y": y, "r": 6.0, "max": maxr, "life": 1.0, "color": color})

    def beam(self, x, y, color):
        self.beams.append({"x": x, "y": y, "life": 1.0, "color": color})

    def float(self, x, y, text, color, size="md"):
        self.floats.append({"x": x, "y": y, "text": text, "color": color, "size": size, "life": 1.0})

    # ---- 更新 ----
    def update(self, dt):
        for p in self.particles:
            p["vy"] += p["g"] * dt; p["x"] += p["vx"] * dt; p["y"] += p["vy"] * dt
            p["vx"] *= (1 - 1.2 * dt); p["life"] -= p["decay"] * dt
            if "rot" in p: p["rot"] += p["vr"] * dt
        self.particles = [p for p in self.particles if p["life"] > 0]
        for r in self.rings:
            r["r"] += (r["max"] - r["r"]) * 6 * dt; r["life"] -= 2.2 * dt
        self.rings = [r for r in self.rings if r["life"] > 0]
        for b in self.beams: b["life"] -= 5 * dt
        self.beams = [b for b in self.beams if b["life"] > 0]
        for f in self.floats: f["y"] -= 45 * dt; f["life"] -= 0.7 * dt
        self.floats = [f for f in self.floats if f["life"] > 0]
        self.shake *= 0.02 ** dt
        self.flash *= 0.02 ** dt

    # ---- 绘制 ----
    def draw_back(self, surf, t):
        surf.blit(self._bg, (0, 0))
        W, H = C.WIDTH, C.HEIGHT
        for sx, sy, z, tw in self.stars:
            y = (sy * H + t * 12 * z) % H
            a = 0.25 + 0.55 * abs(math.sin(t * 1.5 + tw))
            c = int(200 * a * z)
            surf.fill((c, c + 20 if c < 235 else 255, 255 if c else 0), (int(sx * W), int(y), 2 if z > 0.6 else 1, 2 if z > 0.6 else 1))
        # 透视网格
        hz = int(H * 0.62)
        grid = pygame.Surface((W, H - hz), pygame.SRCALPHA)
        for i in range(-10, 11):
            pygame.draw.line(grid, (56, 242, 255, 28), (W / 2 + i * W * 0.08, 0), (W / 2 + i * W * 0.6, H - hz))
        for k in range(12):
            p = ((t * 0.35) + k / 12) % 1
            y = (H - hz) * p * p
            pygame.draw.line(grid, (56, 242, 255, int(90 * p)), (0, y), (W, y))
        surf.blit(grid, (0, hz))
        # 危险线 + 地面辉光
        gl = pygame.Surface((W, 90), pygame.SRCALPHA)
        for y in range(90):
            pygame.draw.line(gl, (*C.PINK, int((y / 90) * (90 + self.flash * 150))), (0, y), (W, y))
        surf.blit(gl, (0, H - 90))
        pygame.draw.line(surf, C.PINK, (0, C.GROUND_Y), (W, C.GROUND_Y), 2)
        # 炮台
        cx = W // 2
        pts = [(cx - 26, C.GROUND_Y), (cx - 12, C.GROUND_Y - 22), (cx + 12, C.GROUND_Y - 22), (cx + 26, C.GROUND_Y)]
        pygame.draw.polygon(surf, C.NEON, pts)
        glow_circle(surf, C.WHITE, (cx, C.GROUND_Y - 14), 5 + 2 * math.sin(t * 6))

    def draw_front(self, surf):
        for b in self.beams:
            w = int(2 + 10 * b["life"])
            pygame.draw.line(surf, b["color"], (C.WIDTH // 2, C.GROUND_Y - 14), (b["x"], b["y"]), w)
            pygame.draw.line(surf, C.WHITE, (C.WIDTH // 2, C.GROUND_Y - 14), (b["x"], b["y"]), 1)
        for r in self.rings:
            rr = int(r["r"])
            if rr > 1:
                s = pygame.Surface((rr * 2 + 8, rr * 2 + 8), pygame.SRCALPHA)
                pygame.draw.circle(s, (*r["color"], int(255 * r["life"])), (rr + 4, rr + 4), rr, max(1, int(3 * r["life"] + 1)))
                surf.blit(s, (r["x"] - rr - 4, r["y"] - rr - 4))
        font = self.fonts["mono"]
        for p in self.particles:
            life = max(0.0, min(1.0, p["life"]))
            if "ch" in p:
                img = font.render(p["ch"], True, p["color"])
                img = pygame.transform.rotate(img, p["rot"])
                img.set_alpha(int(255 * life))
                surf.blit(img, img.get_rect(center=(p["x"], p["y"])))
            else:
                r = p["size"] * life
                if r > 0.5:
                    glow_circle(surf, C.WHITE if p["spark"] else p["color"], (p["x"], p["y"]), r, layers=1)
        for f in self.floats:
            font = self.fonts["big"] if f["size"] == "xl" else self.fonts["cn_lg"] if f["size"] == "lg" else self.fonts["cn"]
            img = font.render(f["text"], True, f["color"])
            img.set_alpha(int(255 * min(1.0, f["life"] * 1.5)))
            surf.blit(img, img.get_rect(center=(f["x"], f["y"])))
