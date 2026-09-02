"""主游戏：状态机(menu / play / pause / over)、单词生成、输入匹配、计分、界面绘制。"""
import math, random, time
import pygame
from . import config as C, audio, words as W
from .fx import FX, glow_text

rnd = random.uniform

# 中文字体候选（Windows: 微软雅黑/黑体；macOS: 苹方；Linux: Noto/文泉驿）
CJK_FONTS = ["microsoftyahei", "msyh", "simhei", "pingfangsc", "pingfang", "hiraginosansgb", "notosanscjksc", "notosanscjk",
             "notosanssc", "wenquanyimicrohei", "wenquanyizenhei", "sourcehansanssc", "droidsansfallback", "arialunicode"]
MONO_FONTS = ["consolas", "jetbrainsmono", "cascadiacode", "menlo", "dejavusansmono", "couriernew"]


def find_font(cands, size, bold=False):
    for name in cands:
        path = pygame.font.match_font(name, bold=bold)
        if path:
            return pygame.font.Font(path, size)
    return pygame.font.SysFont(None, size, bold=bold)


class Word:
    __slots__ = ("text", "meaning", "x", "y", "vy", "color", "wob", "born", "width")

    def __init__(self, text, meaning, x, vy, color, born, width):
        self.text, self.meaning, self.x, self.y, self.vy, self.color = text, meaning, x, -30.0, vy, color
        self.wob, self.born, self.width = rnd(0, 6.28), born, width


class Game:
    def __init__(self, screen):
        self.screen = screen
        self.canvas = pygame.Surface((C.WIDTH, C.HEIGHT))   # 离屏画布，便于整体震屏
        self.clock = pygame.time.Clock()
        cjk_bold = find_font(CJK_FONTS, 22, True)
        self.fonts = {
            "mono": find_font(MONO_FONTS, 30, True),
            "mono_sm": find_font(MONO_FONTS, 18, False),
            "cn": find_font(CJK_FONTS, 20),
            "cn_sm": find_font(CJK_FONTS, 15),
            "cn_lg": find_font(CJK_FONTS, 30, True),
            "big": find_font(CJK_FONTS, 60, True),
            "logo": find_font(MONO_FONTS, 76, True),
            "hud": find_font(MONO_FONTS, 34, True),
            "cn_bold": cjk_bold,
        }
        self.fx = FX(self.fonts)
        self.banks = W.load_banks()
        self.bank_names = list(self.banks.keys())
        self.bank_i = 0
        for i, n in enumerate(self.bank_names):
            if "cet4" in n.lower():
                self.bank_i = i
        self.diff = 1
        self.show_meaning = True
        self.state = "menu"
        self.time = 0.0
        self.reset()

    # ---------------- 状态 ----------------
    def reset(self):
        self.words, self.typed, self.target = [], "", None
        self.score = 0
        self.level = 1
        self.lives = C.LIVES
        self.combo = self.max_combo = self.hits = self.misses = self.keys = self.bad_keys = self.level_hits = self.correct_chars = 0
        self.spawn_t = 1.0
        self.time = 0.0
        self.missed = []
        self.used = set()
        self.echo_red = 0.0

    def start(self):
        self.reset()
        self.state = "play"
        audio.play("start")

    @property
    def bank(self):
        return self.banks[self.bank_names[self.bank_i]]

    # ---------------- 逻辑 ----------------
    def pick_word(self):
        lst = self.bank
        if len(self.used) >= len(lst):
            self.used.clear()
        on_screen = {w.text for w in self.words}
        for _ in range(60):
            i = random.randrange(len(lst))
            w = lst[i]
            if i in self.used or w[0] in on_screen:
                continue
            if self.level < 3 and len(w[0]) > 9 and random.random() < 0.7:
                continue
            self.used.add(i)
            return w
        return random.choice(lst)

    def spawn(self):
        w, m = self.pick_word()
        tw = self.fonts["mono"].size(w)[0]
        d = C.DIFFICULTY[self.diff]
        speed = d["speed"] * (1 + (self.level - 1) * 0.13) * rnd(0.85, 1.2)
        x = rnd(tw / 2 + 30, C.WIDTH - tw / 2 - 30)
        for _ in range(12):
            x = rnd(tw / 2 + 30, C.WIDTH - tw / 2 - 30)
            if not any(abs(o.x - x) < (o.width + tw) / 2 + 30 and o.y < 120 for o in self.words):
                break
        self.words.append(Word(w, m, x, speed, random.choice(C.WORD_COLORS), self.time, tw))

    def key(self, ch):
        self.keys += 1
        t = self.target
        if t is None:
            cands = [w for w in self.words if w.text[0] == ch]
            if cands:
                t = self.target = max(cands, key=lambda w: w.y)
        if t is not None and len(self.typed) < len(t.text) and t.text[len(self.typed)] == ch:
            self.typed += ch
            self.correct_chars += 1
            audio.play("key")
            self.fx.burst(t.x + (len(self.typed) - len(t.text) / 2) * 16 - 8, t.y, t.color, 4, 0.35)
            if self.typed == t.text:
                self.hit(t)
        else:
            self.bad_keys += 1
            audio.play("wrong")
            self.fx.shake = max(self.fx.shake, 4)
            self.combo = 0
            self.echo_red = 0.15

    def hit(self, w):
        self.words.remove(w)
        self.combo += 1
        self.max_combo = max(self.max_combo, self.combo)
        self.hits += 1
        self.level_hits += 1
        mult = 1 + (self.combo // 5) * 0.5
        pts = round((len(w.text) * 10 + max(0, 60 - (self.time - w.born) * 6)) * mult)
        self.score += pts
        self.typed, self.target = "", None
        fx = self.fx
        fx.beam(w.x, w.y, w.color); fx.burst(w.x, w.y, w.color, 60, 1.2); fx.burst(w.x, w.y, C.WHITE, 15, 0.6)
        fx.ring(w.x, w.y, w.color); fx.letters(w.x, w.y, w.text, w.color)
        fx.float(w.x, w.y - 30, f"+{pts}", C.GOLD)
        if w.meaning:
            fx.float(w.x, w.y + 34, w.meaning, C.WHITE, "lg")
        fx.shake = max(fx.shake, 6 + min(self.combo, 20) * 0.5)
        audio.play("hit", self.combo)
        if self.combo % 10 == 0:
            audio.play("combo"); fx.ring(C.WIDTH / 2, C.HEIGHT / 2, C.GOLD, max(C.WIDTH, C.HEIGHT))
            fx.float(C.WIDTH / 2, C.HEIGHT / 2 - 80, f"{self.combo} COMBO!", C.GOLD, "xl")
        if self.level_hits >= C.HITS_PER_LEVEL:
            self.level_hits = 0; self.level += 1
            audio.play("level"); fx.float(C.WIDTH / 2, C.HEIGHT * 0.4, f"LEVEL {self.level}", C.NEON, "xl")
            fx.ring(C.WIDTH / 2, C.HEIGHT * 0.4, C.NEON, max(C.WIDTH, C.HEIGHT) * 0.6)

    def miss(self, w):
        self.words.remove(w)
        if self.target is w:
            self.target, self.typed = None, ""
        self.lives -= 1; self.misses += 1; self.combo = 0
        self.missed.append((w.text, w.meaning))
        fx = self.fx
        fx.burst(w.x, C.GROUND_Y, C.PINK, 50, 1); fx.ring(w.x, C.GROUND_Y, C.PINK, 200); fx.shake = 18; fx.flash = 1
        fx.float(w.x, C.GROUND_Y - 60, f"{w.text}  {w.meaning}", C.PINK, "lg")
        audio.play("miss")
        if self.lives <= 0:
            self.state = "over"
            audio.play("over")

    def update(self, dt):
        self.time += dt
        d = C.DIFFICULTY[self.diff]
        self.spawn_t -= dt
        if self.spawn_t <= 0 and len(self.words) < d["max_on"] + self.level // 2:
            self.spawn()
            self.spawn_t = d["interval"] / (1 + (self.level - 1) * 0.1) * rnd(0.7, 1.2)
        for w in list(self.words):
            w.y += w.vy * dt
            if w.y >= C.GROUND_Y:
                self.miss(w)
        self.echo_red = max(0.0, self.echo_red - dt)

    # ---------------- 输入 ----------------
    def handle(self, ev):
        if ev.type != pygame.KEYDOWN:
            return
        k = ev.key
        if self.state == "menu":
            if k in (pygame.K_RETURN, pygame.K_SPACE): self.start()
            elif k == pygame.K_LEFT: self.bank_i = (self.bank_i - 1) % len(self.bank_names)
            elif k == pygame.K_RIGHT: self.bank_i = (self.bank_i + 1) % len(self.bank_names)
            elif k == pygame.K_UP: self.diff = (self.diff - 1) % len(C.DIFFICULTY)
            elif k == pygame.K_DOWN: self.diff = (self.diff + 1) % len(C.DIFFICULTY)
            elif k == pygame.K_TAB: self.show_meaning = not self.show_meaning
            elif k == pygame.K_F1: audio.toggle()
            elif k == pygame.K_ESCAPE: pygame.event.post(pygame.event.Event(pygame.QUIT))
        elif self.state == "play":
            if k == pygame.K_ESCAPE: self.state = "pause"
            elif k == pygame.K_BACKSPACE:
                self.typed = self.typed[:-1]
                if not self.typed: self.target = None
            elif k == pygame.K_F1: audio.toggle()
            elif ev.unicode and (ev.unicode.isalpha() or ev.unicode in "'-") and ev.unicode.isascii() and not (ev.mod & (pygame.KMOD_CTRL | pygame.KMOD_ALT)):
                self.key(ev.unicode.lower())
        elif self.state == "pause":
            if k in (pygame.K_ESCAPE, pygame.K_RETURN, pygame.K_SPACE): self.state = "play"
            elif k == pygame.K_q: self.state = "menu"
        elif self.state == "over":
            if k in (pygame.K_RETURN, pygame.K_SPACE): self.start()
            elif k in (pygame.K_ESCAPE, pygame.K_q): self.state = "menu"

    # ---------------- 绘制 ----------------
    def draw(self):
        s = self.screen
        fx = self.fx
        canvas = self.canvas
        fx.draw_back(canvas, self.time if self.state != "menu" else time.time() % 1000)
        if self.state != "menu":
            self.draw_words(canvas)
        fx.draw_front(canvas)
        # 震屏：整张画面随机偏移后贴到窗口上
        ox = oy = 0
        if fx.shake > 0.3:
            ox, oy = rnd(-fx.shake, fx.shake), rnd(-fx.shake, fx.shake)
            s.fill(C.BG_BOTTOM)
        s.blit(canvas, (ox, oy))
        canvas = s
        if self.state != "menu":
            self.draw_hud(canvas)
        if self.state == "menu": self.draw_menu()
        elif self.state == "pause": self.draw_panel("已暂停  PAUSED", ["Enter / Esc  继续", "Q  返回主菜单"])
        elif self.state == "over": self.draw_over()

    def draw_words(self, s):
        mono, cn = self.fonts["mono"], self.fonts["cn_sm"]
        for w in self.words:
            is_t = w is self.target
            danger = (C.GROUND_Y - w.y) < 140
            x = w.x + math.sin(self.time * 2 + w.wob) * 3
            total = mono.size(w.text)[0]
            chw = total / len(w.text)
            x0 = x - total / 2
            if is_t:
                # 锁定框 + 光晕
                pad = 12
                h = 44 + (16 if self.show_meaning and w.meaning else 0)
                box = pygame.Surface((int(total + pad * 2), h), pygame.SRCALPHA)
                pygame.draw.rect(box, (*w.color, 40), box.get_rect(), border_radius=8)
                pygame.draw.rect(box, (*w.color, 160), box.get_rect(), 2, border_radius=8)
                s.blit(box, (x0 - pad, w.y - 22))
            for i, ch in enumerate(w.text):
                done = is_t and i < len(self.typed)
                col = C.WHITE if done else ((255, 179, 220) if danger else w.color)
                glow_text(s, mono, ch, col, (x0 + i * chw + chw / 2, w.y), glow=done or is_t or danger)
            if self.show_meaning and w.meaning:
                img = cn.render(w.meaning, True, C.WHITE if is_t else C.DIM)
                s.blit(img, img.get_rect(center=(x, w.y + 26)))

    def draw_hud(self, s):
        hud, sm, cn = self.fonts["hud"], self.fonts["mono_sm"], self.fonts["cn_sm"]
        s.blit(cn.render("SCORE 分数", True, C.DIM), (20, 12))
        glow_text(s, hud, str(self.score), C.NEON, (20 + hud.size(str(self.score))[0] / 2, 48))
        for i in range(C.LIVES):
            col = C.PINK if i < self.lives else (40, 40, 60)
            pygame.draw.rect(s, col, (20 + i * 28, 72, 22, 8), border_radius=4)
        s.blit(cn.render("LEVEL 等级", True, C.DIM), cn.render("LEVEL 等级", True, C.DIM).get_rect(center=(C.WIDTH / 2, 20)))
        glow_text(s, hud, str(self.level), C.NEON, (C.WIDTH / 2, 48))
        nm = cn.render(self.bank_names[self.bank_i], True, C.DIM); s.blit(nm, nm.get_rect(center=(C.WIDTH / 2, 76)))
        acc = round((self.keys - self.bad_keys) / self.keys * 100) if self.keys else 100
        wpm = round(self.correct_chars / 5 / (self.time / 60)) if self.time > 3 else 0
        lbl = cn.render("ACCURACY 准确率", True, C.DIM); s.blit(lbl, lbl.get_rect(topright=(C.WIDTH - 20, 12)))
        txt = f"{acc}%"; glow_text(s, hud, txt, C.NEON, (C.WIDTH - 20 - hud.size(txt)[0] / 2, 48))
        wp = sm.render(f"{wpm} WPM", True, C.DIM); s.blit(wp, wp.get_rect(topright=(C.WIDTH - 20, 68)))
        if self.combo >= 3:
            glow_text(s, self.fonts["hud"], str(self.combo), C.GOLD, (C.WIDTH / 2, 110))
            c = sm.render("C O M B O", True, C.GOLD); s.blit(c, c.get_rect(center=(C.WIDTH / 2, 136)))
        # 输入回显
        col = C.PINK if self.echo_red > 0 else C.WHITE
        cursor = "_" if int(self.time * 2) % 2 == 0 else " "
        glow_text(s, self.fonts["hud"], self.typed + cursor, col, (C.WIDTH / 2, C.HEIGHT - 50))
        hint = cn.render("Esc 暂停   F1 音效开关" + ("" if audio.enabled() else "（已静音）"), True, (90, 100, 120))
        s.blit(hint, hint.get_rect(midbottom=(C.WIDTH / 2, C.HEIGHT - 8)))

    def draw_panel(self, title, lines, w=640, h=None):
        h = h or (120 + 34 * len(lines))
        ov = pygame.Surface((C.WIDTH, C.HEIGHT), pygame.SRCALPHA); ov.fill((5, 7, 15, 190)); self.screen.blit(ov, (0, 0))
        panel = pygame.Surface((w, h), pygame.SRCALPHA)
        pygame.draw.rect(panel, (8, 12, 28, 225), panel.get_rect(), border_radius=18)
        pygame.draw.rect(panel, (*C.NEON, 70), panel.get_rect(), 1, border_radius=18)
        r = panel.get_rect(center=(C.WIDTH / 2, C.HEIGHT / 2)); self.screen.blit(panel, r)
        glow_text(self.screen, self.fonts["cn_lg"], title, C.NEON, (C.WIDTH / 2, r.top + 50))
        for i, ln in enumerate(lines):
            img = self.fonts["cn"].render(ln, True, (200, 220, 235)); self.screen.blit(img, img.get_rect(center=(C.WIDTH / 2, r.top + 100 + i * 34)))
        return r

    def draw_menu(self):
        s = self.screen
        glow_text(s, self.fonts["logo"], "WORD STRIKE", C.NEON, (C.WIDTH / 2, C.HEIGHT * 0.22))
        sub = self.fonts["mono_sm"].render("T Y P E   ·   S T R I K E   ·   R E M E M B E R", True, C.DIM); s.blit(sub, sub.get_rect(center=(C.WIDTH / 2, C.HEIGHT * 0.22 + 60)))
        cn = self.fonts["cn"]
        n = len(self.bank)
        lines = [
            f"◀  词库：{self.bank_names[self.bank_i]}（{n} 词）  ▶        ← → 切换",
            f"▲  难度：{C.DIFFICULTY[self.diff]['name']}  ▼        ↑ ↓ 切换",
            f"Tab  中文提示：{'开' if self.show_meaning else '关'}          F1  音效：{'开' if audio.enabled() else '关'}",
            "",
            "单词从天而降，敲出它们把它们击碎！打完整个单词即击中并显示释义。",
            "单词落到底部会扣一条生命。Backspace 删除，Esc 暂停。",
            "把 .txt 词库文件放进 words 文件夹即可增加新词库。",
        ]
        for i, ln in enumerate(lines):
            img = cn.render(ln, True, C.NEON if i < 3 else (170, 190, 210)); s.blit(img, img.get_rect(center=(C.WIDTH / 2, C.HEIGHT * 0.42 + i * 34)))
        pulse = 0.6 + 0.4 * math.sin(time.time() * 4)
        col = tuple(int(c * pulse + 255 * (1 - pulse)) for c in C.GOLD)
        glow_text(s, self.fonts["cn_lg"], "按 Enter 开始游戏", col, (C.WIDTH / 2, C.HEIGHT * 0.8))

    def draw_over(self):
        acc = round((self.keys - self.bad_keys) / self.keys * 100) if self.keys else 100
        uniq = dict(self.missed)
        lines = [f"得分 {self.score}      击中 {self.hits}      最高连击 {self.max_combo}      准确率 {acc}%", "", "需要复习的单词："]
        items = [f"{w}  {m}" for w, m in uniq.items()][:8]
        if not items: items = ["全部击中，太强了！"]
        elif len(uniq) > 8: items.append(f"…还有 {len(uniq) - 8} 个")
        lines += items + ["", "Enter 再来一局      Q 返回主菜单"]
        self.draw_panel("GAME OVER", lines, w=760)

    # ---------------- 主循环 ----------------
    def run(self):
        running = True
        while running:
            dt = min(0.05, self.clock.tick(C.FPS) / 1000)
            for ev in pygame.event.get():
                if ev.type == pygame.QUIT: running = False
                else: self.handle(ev)
            if self.state == "play": self.update(dt)
            self.fx.update(dt)
            self.draw()
            pygame.display.flip()
