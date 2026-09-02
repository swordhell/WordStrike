"""词库加载：扫描 words/ 目录下所有 .txt / .json 文件，每个文件就是一个词库。

.txt 格式：每行「单词 释义」（空格、逗号、Tab 分隔都行），# 开头为注释
.json 格式：[["word","释义"], ...] 或 [{"word": "...", "meaning": "..."}, ...]
"""
import os, re, json
from . import config

LINE_RE = re.compile(r"^([A-Za-z'\-]+)[\s,\t，:：|]*(.*)$")


def _normalize(items):
    out = []
    for it in items:
        if isinstance(it, (list, tuple)) and it:
            w, m = str(it[0]), str(it[1]) if len(it) > 1 else ""
        elif isinstance(it, dict):
            w = it.get("word") or it.get("w") or it.get("en") or ""
            m = it.get("meaning") or it.get("m") or it.get("cn") or it.get("zh") or ""
        elif isinstance(it, str):
            w, m = it, ""
        else:
            continue
        w = w.strip().lower()
        if re.fullmatch(r"[a-z][a-z'\-]*", w):
            out.append((w, str(m).strip()))
    return out


def parse_text(text: str):
    text = text.strip()
    if text.startswith("[") or text.startswith("{"):
        try:
            j = json.loads(text)
            if isinstance(j, dict):
                j = j.get("words") or list(j.items())
            return _normalize(j)
        except json.JSONDecodeError:
            pass
    items = []
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        m = LINE_RE.match(line)
        if m:
            items.append((m.group(1), m.group(2)))
    return _normalize(items)


def load_banks():
    """返回 {词库名: [(word, meaning), ...]}，按文件名排序。"""
    banks = {}
    if os.path.isdir(config.WORDS_DIR):
        for fn in sorted(os.listdir(config.WORDS_DIR)):
            if fn.lower().endswith((".txt", ".json", ".csv")):
                path = os.path.join(config.WORDS_DIR, fn)
                try:
                    with open(path, encoding="utf-8-sig") as f:
                        words = parse_text(f.read())
                except Exception as e:  # 单个词库坏了不影响其它
                    print("词库读取失败:", fn, e)
                    continue
                if len(words) >= 3:
                    banks[os.path.splitext(fn)[0]] = words
    if not banks:
        banks["内置示例"] = [("hello", "你好"), ("world", "世界"), ("python", "蟒蛇"), ("strike", "打击")]
    return banks
