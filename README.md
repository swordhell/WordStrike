# WordStrike · 单词打击

一个「敲键盘打单词」的背单词游戏，有两个版本，玩法完全一样：

| 版本 | 位置 | 怎么玩 | 适合 |
|---|---|---|---|
| 网页版（HTML + JS + Canvas） | `index.html` | 双击打开即可，任何浏览器 | 自己电脑上随手玩、手机也能看；**含字母指法、小鹤/自然码双拼训练、口诀助记与 TTS** |
| **竖式乘法比赛（Web）** | `math.html` | 双击打开或在首页点「🧮 竖式乘法比赛」 | **随机 3位数×3位数 竖式出题、多人多次停止计时比赛、分步进位核对与错位标红查错** |
| **三角函数课堂（Web + GeoGebra）** | `trig.html` / `trig_lesson.ggb` | 双击打开 `trig.html`，或用 GeoGebra 计算器套件打开 `trig_lesson.ggb` | **摩天轮单位圆 + 正弦波浪动画、滑梯缩放比例实验、特殊角测验与家长 15 分钟讲解剧本** |
| **Android 安装包「学习数学」** | `android/dist/学习数学.apk` | 传到安卓手机/平板直接安装，或运行 `./android/build_apk.sh` 重新打包 | **44 KB 纯离线原生 WebView 应用，内置竖式乘法大挑战 + 三角函数课堂，零权限需求** |
| **C 语言终端版（零依赖）** | `c/` | `make -C c && ./c/wordstrike` | **极低占用、稳定 60 FPS、纯终端练小鹤双拼（含口诀、终端虚拟键盘、macOS `say` 语音播报）** |
| Python 版（pygame） | `python/` | `python main.py` 或打包成 `.exe` | 发给别人、不想开浏览器、想改代码学习 |

玩法：单词从天而降，键盘敲出它就会被激光击碎，同时弹出中文释义；单词落到底部的粉色危险线就扣一条命，5 条命用完游戏结束，结算页会列出你没打中的单词供复习。连击越高分数倍率越高，每击中 10 个升一级，越来越快。

---

## 一、网页版结构

```
WordStrike/
├── index.html        ← 整个游戏（HTML + CSS + JS 都在这一个文件里）
└── words/
    ├── cet4.js       ← 默认词库：四级核心 700 词（JS 格式，双击 index.html 也能读到）
    ├── cet4.json     ← 同一份词库的 JSON 版，可在游戏内「词库」面板上传
    └── hanzi.js      ← 双拼训练（小鹤 / 自然码）用的常用汉字 / 词语（带拼音，可自行追加）
```

### 三种模式（网页版）

| 模式 | 内容 |
|---|---|
| ⚔️ 单词打击 | 原玩法：英文单词落下，敲出并记住释义 |
| ⌨️ 字母指法 | 10 课：基准键（左手 / 右手 / 双手）→ 上排 → 下排 → 食指扩展 → 无名指小指 → 全键盘 → 字母组合连打 |
| 🀄 双拼训练 | 支持 **小鹤双拼（默认）** 与 **自然码双拼** 一键切换。小鹤含 11 课：口诀助记韵母 → 上/中/下排韵母 → 全部韵母 → zh/ch/sh 声母 → 零声母 → 口诀词语连打 → 常用汉字 → 常用词语 → 综合挑战 |

训练模式下每课有固定题数，打完结算给 ★ 评级（准确率 ≥97% 且零漏 = 三星），星级保存在浏览器里，结算页可「只练错的」或直接「下一课」。

### 键位提示系统

- **屏幕键盘**：按手指分色（小指粉 / 无名指紫 / 中指绿 / 食指青·黄），F、J 有凸点标记；双拼模式下键帽显示当前方案对应的韵母，键盘顶部同步显示记忆口诀。
- **提示**：目标键放大 + 脉冲发光，上方气泡显示「键 · 手指 · 韵母（口诀字）」，两侧手型图高亮该用的手指。按错的键闪红，按对闪绿。
- **提示时机**：总是提示 / 延迟 1.2 秒后提示（按错立即提示，附提示音）/ 不提示。
- **薄弱键位**：每个键的对错次数跨局累计，主菜单和结算页列出错误率最高的键。
- **练习模式**：不扣生命、下落速度 60%，适合刚开始学指法。
- **中文语音播报（TTS）**：双拼模式击中目标时调用浏览器内置 Web Speech API 朗读对应的汉字、词语或韵母例字，强化音形键位记忆；可在主菜单或底部「🗣️ 语音」按钮随时开关。

**小鹤双拼口诀**：`快迎两王软草走，特约秋云为见面；夏娃怂恿书痴追，更待滨鸟分撇航。`（游戏内「📖 键位表 & 口诀」可随时查看或自定义编辑，游戏中也能直接点底部「📖 键位/口诀」暂停查阅）。

- 小鹤双拼键位：韵母 `q=iu w=ei e=e r=uan t=üe y=un u=u i=i o=o/uo p=ie a=a s=ong/iong d=ai f=en g=eng h=ang j=an k=uai/ing l=iang/uang z=ou x=ia/ua c=ao v=ü/ui b=in n=iao m=ian`，声母 `zh=v ch=i sh=u`，零声母 `a=aa o=oo e=ee ai an ao ei en er ou 直打，ang=ah eng=eg`。
- 自然码键位：韵母 `q=iu w=ia/ua e=e r=uan/er t=üe y=ing/uai u=u i=i o=o/uo p=un a=a s=ong/iong d=iang/uang f=en g=eng h=ang j=an k=ao l=ai z=ei x=ie c=iao v=ü/ui b=ou n=in m=ian`，声母 `zh=v ch=i sh=u`，零声母规则相同。

`index.html` 内部新增模块：`SP`（小鹤 & 自然码双拼引擎 + 口诀持久化）、`Lessons`（课程生成器）、`KB`（虚拟键盘 / 口诀条 / 手型 / 提示气泡）、`Stats`（键位统计 / 星级）。

`index.html` 内部分成 5 段，每段开头都有注释：

| 模块 | 作用 |
|---|---|
| `Audio_` | 用 WebAudio 实时合成音效（按键、击中、连击、失误、升级、结束），不需要任何音频文件 |
| `Bank` | 词库：读取 `window.WORD_BANKS`、解析上传/粘贴的 txt / json、把自定义词库存进浏览器 localStorage |
| `FX` | 特效：星空 + 透视网格背景、粒子爆炸、字母碎片、冲击波圆环、激光、浮动文字、震屏、红闪 |
| `Game` | 主逻辑：状态机 (menu / play / pause / over)、生成单词、输入匹配与锁定、计分、升级 |
| `UI` | 把分数、生命、连击、结算等同步到 HUD 和弹窗 |

### 更换网页版词库（三种方式）

1. **游戏内上传**：点「📚 词库」→ 选择 `.txt` / `.json` 文件 → 起个名字 → 保存并使用。词库存在浏览器里，下次打开还在。
2. **直接粘贴**：同一个面板里的文本框，每行 `单词 释义`，粘进去保存即可。
3. **改文件**：复制 `words/cet4.js` 为 `words/cet6.js`，把里面的名字和单词改掉，然后在 `index.html` 底部 `<script src="words/cet4.js">` 旁边加一行 `<script src="words/cet6.js"></script>`。

词库文本格式（`.txt`）：
```
# 井号开头是注释
abandon 放弃；抛弃
ability,能力
absorb	吸收
```
JSON 格式：`[["abandon","放弃"],["ability","能力"]]` 或 `[{"word":"abandon","meaning":"放弃"}]`。

---

## 二、Python 版结构

```
python/
├── main.py                 ← 入口：初始化 pygame 窗口，创建 Game 并进入主循环
├── run.bat                 ← Windows 一键运行（自动装依赖）
├── build_exe.bat           ← Windows 一键打包成 WordStrike.exe
├── requirements.txt        ← 依赖：pygame、numpy
├── words/
│   └── cet4.txt            ← 词库。这个文件夹里每个 .txt/.json 就是一个词库，文件名就是词库名
└── wordstrike/             ← 游戏包
    ├── config.py           ← 常量：窗口大小、颜色、生命数、难度表（速度/间隔/同屏数）
    ├── words.py            ← 扫描 words/ 目录加载词库，解析 txt / json
    ├── audio.py            ← 用 numpy 合成波形 → pygame Sound，8 种音效，带缓存
    ├── fx.py               ← 特效系统：粒子、字母碎片、圆环、激光、浮字、震屏、发光文字
    └── game.py             ← Game 类：状态机、单词生成、按键匹配、计分、菜单/HUD/结算绘制
```

### 一帧是怎么跑的（`game.py` → `Game.run`）

```
每帧 (60 FPS)：
  1. 取事件 → handle()      键盘：字母匹配 / Backspace / Esc 暂停 / 菜单切换
  2. 若在游戏中 → update(dt)  倒计时生成新单词；所有单词 y += 速度*dt；落到底线 → miss()
  3. fx.update(dt)           粒子受重力、圆环扩散、激光淡出、浮字上飘、震屏衰减
  4. draw()                  背景 → 单词 → 特效 →（整张画布随机偏移＝震屏）→ HUD → 菜单/弹窗
  5. display.flip()
```

按键匹配规则（`Game.key`）：没有锁定目标时，按下的字母会锁定屏幕上**最低**的、以该字母开头的单词；之后只有敲对下一个字母才算数，敲错扣准确率、清零连击、屏幕抖一下；整个单词敲完 → `hit()`：加分、放特效、播音效、显示释义。

### 操作键

| 键 | 作用 |
|---|---|
| `Enter` | 开始 / 再来一局 |
| `← →` | 主菜单切换词库 |
| `↑ ↓` | 主菜单切换难度（轻松 / 普通 / 困难 / 地狱） |
| `Tab` | 主菜单开关中文提示（关掉就是纯听写模式） |
| `F1` | 音效开关 |
| `Esc` | 暂停 / 继续 |
| `Backspace` | 删一个字母 |

### 更换 Python 版词库

把任意 `.txt` 或 `.json` 文件丢进 `python/words/` 文件夹即可，格式和网页版完全一样。文件名就是游戏里显示的词库名，比如 `六级核心.txt`。多个文件 = 多个词库，主菜单用 `← →` 切换。

想调手感就改 `config.py`：`DIFFICULTY` 里的 `speed`（下落速度）、`interval`（生成间隔秒）、`max_on`（同屏单词数），`LIVES`（生命数），`HITS_PER_LEVEL`（每几个单词升一级）。

---

## 三、Windows 部署（发给外甥的完整步骤）

### 方案 A：打包成 exe（推荐，对方不用装任何东西）

在**你自己**的 Windows 电脑上做一次：

1. 安装 Python：到 https://www.python.org/downloads/ 下载 Windows 安装包，安装时**一定勾选 "Add python.exe to PATH"**，其余默认下一步。
2. 双击 `python/build_exe.bat`。它会自动安装 pygame、numpy、PyInstaller，然后打包，大约 1～3 分钟。
   （如果 Windows 提示"已保护你的电脑"，点"更多信息 → 仍要运行"。）
3. 完成后 `python/dist/` 里会有 **`WordStrike.exe`** 和 **`words`** 文件夹。
4. 把 `dist` 文件夹整个压缩成 zip，微信/QQ/网盘发给外甥。

外甥那边：解压 → 双击 `WordStrike.exe` 开玩。`exe` 和 `words` 文件夹必须放在一起（exe 启动时从旁边的 `words` 文件夹读词库，所以他自己也能往里加词库）。第一次运行 Windows Defender 可能弹"已保护你的电脑"，点"更多信息 → 仍要运行"即可（PyInstaller 打包的程序没有数字签名，属正常现象）。

### 方案 B：直接发源码（对方电脑装 Python）

1. 把整个 `python/` 文件夹压缩发过去。
2. 对方安装 Python（同上，记得勾 PATH）。
3. 解压后双击 `run.bat`：脚本会自动检测并安装 pygame / numpy（用清华镜像，国内很快），然后启动游戏。
4. 以后每次玩都双击 `run.bat`，或者在文件夹里打开命令行输入 `python main.py`。

### 方案 C：网页版，零安装

把 `index.html` 和 `words` 文件夹一起压缩发过去，解压后双击 `index.html` 就能在浏览器里玩。这是最简单的方式，只是不如 exe 有"游戏"的感觉。

### 常见问题

- **中文显示成方块**：Python 版会自动找微软雅黑 / 黑体，Windows 自带，一般不会有问题。如果系统很精简，装个中文字体即可；也可以在 `game.py` 顶部 `CJK_FONTS` 列表里加上你有的字体名。
- **没有声音**：按 `F1` 看是否被静音；或者系统没有音频设备，游戏会自动跳过音效继续运行。
- **`pip install` 很慢 / 失败**：`run.bat` 已经用了清华镜像；手动装可以用 `python -m pip install pygame numpy -i https://pypi.tuna.tsinghua.edu.cn/simple`。
- **打包后 exe 很大（30MB+）**：正常，里面带了 Python 解释器和 numpy。
- **想改窗口大小**：`config.py` 里的 `WIDTH, HEIGHT`；窗口本身也可以拖拽缩放。
