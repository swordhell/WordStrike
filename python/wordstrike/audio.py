"""音效：用 numpy 实时合成波形，不需要任何音频文件。"""
import numpy as np
import pygame

SR = 44100
_enabled = True
_cache = {}


def init():
    try:
        pygame.mixer.pre_init(SR, -16, 2, 512)
        pygame.mixer.init()
        pygame.mixer.set_num_channels(24)
    except pygame.error as e:
        global _enabled
        _enabled = False
        print("音频不可用:", e)


def toggle():
    global _enabled
    _enabled = not _enabled
    return _enabled


def enabled():
    return _enabled


def _env(n, attack=0.005, decay=None):
    t = np.linspace(0, 1, n)
    a = int(attack * SR)
    env = np.exp(-t * 6)
    if a > 0:
        env[:a] *= np.linspace(0, 1, a)
    return env


def _osc(freq, dur, kind="sine", vol=0.3, slide=0.0):
    n = int(SR * dur)
    t = np.arange(n) / SR
    f = freq + slide * (t / dur)
    phase = 2 * np.pi * np.cumsum(np.maximum(f, 20)) / SR
    if kind == "square":
        w = np.sign(np.sin(phase))
    elif kind == "saw":
        w = 2 * ((phase / (2 * np.pi)) % 1) - 1
    elif kind == "tri":
        w = 2 * np.abs(2 * ((phase / (2 * np.pi)) % 1) - 1) - 1
    else:
        w = np.sin(phase)
    return w * _env(n) * vol


def _noise(dur, vol=0.3):
    n = int(SR * dur)
    w = np.random.uniform(-1, 1, n) * np.power(1 - np.arange(n) / n, 2)
    # 简易低通：滑动平均
    k = 8
    w = np.convolve(w, np.ones(k) / k, mode="same")
    return w * vol


def _mix(*parts):
    """parts: (waveform, 起始延迟秒)。混合成一个立体声 Sound。"""
    total = max(int(SR * d) + len(w) for w, d in parts)
    buf = np.zeros(total)
    for w, d in parts:
        s = int(SR * d)
        buf[s:s + len(w)] += w
    buf = np.clip(buf, -1, 1)
    arr = (buf * 32767 * 0.6).astype(np.int16)
    return pygame.sndarray.make_sound(np.column_stack([arr, arr]).copy())


def _get(name, builder):
    if name not in _cache:
        _cache[name] = builder()
    return _cache[name]


def play(name, *args):
    if not _enabled or not pygame.mixer.get_init():
        return
    try:
        snd = None
        if name == "key":
            snd = _get("key", lambda: _mix((_osc(1300, 0.05, "square", 0.08, -400), 0)))
        elif name == "wrong":
            snd = _get("wrong", lambda: _mix((_osc(160, 0.15, "saw", 0.2, -60), 0)))
        elif name == "hit":
            combo = min(args[0] if args else 0, 24)
            base = 440 * (1.06 ** combo)
            snd = _get(f"hit{combo}", lambda: _mix((_osc(base, 0.12, "tri", 0.25, 300), 0), (_osc(base * 1.5, 0.25, "sine", 0.18), 0.04), (_noise(0.25, 0.35), 0)))
        elif name == "miss":
            snd = _get("miss", lambda: _mix((_osc(220, 0.4, "saw", 0.3, -150), 0), (_osc(110, 0.5, "square", 0.2, -60), 0.05), (_noise(0.4, 0.4), 0)))
        elif name == "level":
            snd = _get("level", lambda: _mix(*[(_osc(f, 0.25, "tri", 0.25), i * 0.09) for i, f in enumerate([523, 659, 784, 1046])]))
        elif name == "combo":
            snd = _get("combo", lambda: _mix((_osc(880, 0.08, "sine", 0.2, 600), 0), (_osc(1320, 0.12, "sine", 0.15, 400), 0.06)))
        elif name == "over":
            snd = _get("over", lambda: _mix(*[(_osc(f, 0.45, "saw", 0.25, -40), i * 0.28) for i, f in enumerate([392, 330, 262, 196])]))
        elif name == "start":
            snd = _get("start", lambda: _mix(*[(_osc(f, 0.2, "tri", 0.25), i * 0.08) for i, f in enumerate([262, 392, 523, 784])]))
        if snd:
            snd.play()
    except Exception as e:
        print("播放音效失败:", e)
