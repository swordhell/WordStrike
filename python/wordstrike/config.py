"""全局常量：窗口尺寸、颜色、难度表。改这里就能调手感。"""
import os, sys

WIDTH, HEIGHT = 1280, 800
FPS = 60
TITLE = "WordStrike · 单词打击"

# 资源根目录：兼容 PyInstaller 打包后的 _MEIPASS 与直接运行两种情况
def base_dir():
    if getattr(sys, "frozen", False):
        return os.path.dirname(sys.executable)
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

WORDS_DIR = os.path.join(base_dir(), "words")

# 颜色 (R, G, B)
BG_TOP, BG_BOTTOM = (7, 10, 28), (11, 4, 22)
NEON = (56, 242, 255)
PINK = (255, 60, 172)
GOLD = (255, 209, 102)
WHITE = (255, 255, 255)
DIM = (150, 170, 190)
WORD_COLORS = [(56, 242, 255), (255, 60, 172), (255, 209, 102), (124, 255, 107), (199, 125, 255), (255, 140, 66)]

GROUND_Y = HEIGHT - 100      # 危险线：单词落到这里就算 miss
LIVES = 5
HITS_PER_LEVEL = 10

# 难度：下落速度(px/s)、生成间隔(s)、同屏最多单词数
DIFFICULTY = [
    {"name": "轻松 Easy",    "speed": 24, "interval": 3.2, "max_on": 4},
    {"name": "普通 Normal",  "speed": 34, "interval": 2.5, "max_on": 5},
    {"name": "困难 Hard",    "speed": 48, "interval": 1.9, "max_on": 7},
    {"name": "地狱 Insane",  "speed": 66, "interval": 1.4, "max_on": 9},
]
