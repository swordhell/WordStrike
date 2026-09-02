"""WordStrike 入口：python main.py"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import pygame
from wordstrike import config as C, audio
from wordstrike.game import Game


def main():
    audio.init()          # 必须在 pygame.init() 之前设置 mixer 参数
    pygame.init()
    pygame.display.set_caption(C.TITLE)
    flags = pygame.SCALED | pygame.RESIZABLE
    screen = pygame.display.set_mode((C.WIDTH, C.HEIGHT), flags)
    Game(screen).run()
    pygame.quit()


if __name__ == "__main__":
    main()
