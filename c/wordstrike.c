/*
 * WordStrike Terminal Edition (C11, zero external dependencies)
 * 支持：小鹤双拼（默认）+ 口诀助记 + 自然码双拼 + 字母指法
 * 特性：单次 write 双缓冲 60FPS 零闪烁渲染、终端虚拟键盘与键位高亮、
 *       自动加载 ../words/hanzi.js、macOS 原生 say 中文语音播报 (TTS)
 *
 * 编译：make  (或 cc -O2 -Wall -Wextra -std=c11 wordstrike.c -o wordstrike -lm)
 * 运行：./wordstrike
 */

#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* =====================================================================
 * ANSI / Terminal & Frame Buffer
 * ===================================================================== */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Buf;

static void buf_init(Buf *b, size_t cap) {
    b->data = malloc(cap);
    b->len = 0;
    b->cap = cap;
}
static void buf_clear(Buf *b) { b->len = 0; }
static void buf_append(Buf *b, const char *s, size_t n) {
    if (b->len + n + 1 > b->cap) {
        while (b->len + n + 1 > b->cap) b->cap *= 2;
        b->data = realloc(b->data, b->cap);
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
}
static void buf_str(Buf *b, const char *s) { buf_append(b, s, strlen(s)); }
static void buf_fmt(Buf *b, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n > 0) buf_append(b, tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
}
static void buf_move(Buf *b, int r, int c) {
    if (r < 1) r = 1;
    if (c < 1) c = 1;
    buf_fmt(b, "\x1b[%d;%dH", r, c);
}

static struct termios orig_term;
static bool term_raw = false;
static volatile sig_atomic_t g_quit = 0;
static volatile sig_atomic_t g_resized = 1;
static int W = 100, H = 32;

static void on_sig(int sig) {
    if (sig == SIGWINCH) g_resized = 1;
    else g_quit = 1;
}

static void term_restore(void) {
    if (term_raw) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_term);
        term_raw = false;
        const char *seq = "\x1b[0m\x1b[?25h\x1b[?1049l";
        if (write(STDOUT_FILENO, seq, strlen(seq)) < 0) {}
    }
}

static void term_enter(void) {
    if (!isatty(STDIN_FILENO)) {
        fprintf(stderr, "WordStrike 需要在交互式终端中运行。\n");
        exit(1);
    }
    tcgetattr(STDIN_FILENO, &orig_term);
    atexit(term_restore);
    struct termios raw = orig_term;
    raw.c_iflag &= ~(ICRNL | IXON | BRKINT | INPCK | ISTRIP);
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    term_raw = true;
    const char *seq = "\x1b[?1049h\x1b[?25l\x1b[2J";
    if (write(STDOUT_FILENO, seq, strlen(seq)) < 0) {}
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);
    signal(SIGWINCH, on_sig);
}

static void term_size(void) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        W = ws.ws_col;
        H = ws.ws_row;
    }
    g_resized = 0;
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

/* Estimate terminal display column width of UTF-8 string (ASCII=1, CJK/wide=2) */
static int utf8_width(const char *s) {
    int w = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if (*p < 0x80) { w += 1; p += 1; }
        else if ((*p & 0xE0) == 0xC0) { w += 1; p += (p[1] ? 2 : 1); }
        else if ((*p & 0xF0) == 0xE0) {
            /* Most 3-byte UTF-8 used here (CJK, fullwidth punctuation) are width 2;
               box-drawing (U+2500..257F) and middle-dot/symbols are width 1 */
            uint32_t cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            bool wide = (cp >= 0x2E80 && cp <= 0x9FFF) || (cp >= 0xF900 && cp <= 0xFAFF) ||
                        (cp >= 0xFF01 && cp <= 0xFF60) || (cp >= 0x3000 && cp <= 0x303F);
            w += wide ? 2 : 1;
            p += (p[1] && p[2]) ? 3 : 1;
        } else if ((*p & 0xF8) == 0xF0) {
            w += 2;
            p += (p[1] && p[2] && p[3]) ? 4 : 1;
        } else { p += 1; }
    }
    return w;
}

/* =====================================================================
 * macOS Native TTS (non-blocking via fork + /usr/bin/say)
 * ===================================================================== */
static pid_t g_tts_pid = -1;
static bool g_tts_on = true;

static void tts_reap(void) {
    if (g_tts_pid > 0) {
        int status;
        if (waitpid(g_tts_pid, &status, WNOHANG) > 0) g_tts_pid = -1;
    }
}

static void tts_stop(void) {
    if (g_tts_pid > 0) {
        kill(g_tts_pid, SIGTERM);
        waitpid(g_tts_pid, NULL, 0);
        g_tts_pid = -1;
    }
}

static void tts_speak(const char *text) {
#ifdef __APPLE__
    if (!g_tts_on || !text || !*text) return;
    tts_stop();
    pid_t pid = fork();
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        execl("/usr/bin/say", "say", "-r", "230", text, (char *)NULL);
        _exit(1);
    } else if (pid > 0) {
        g_tts_pid = pid;
    }
#else
    (void)text;
#endif
}

/* =====================================================================
 * Shuangpin Engine: 小鹤双拼 (Xiaohe) & 自然码 (ZRM)
 * ===================================================================== */
typedef enum { SCHEME_XIAOHE = 0, SCHEME_ZRM = 1 } SchemeId;

typedef struct {
    const char *fin;
    char key;
    const char *ex_hz;
    const char *ex_py;
} FinalEntry;

static const FinalEntry XIAOHE_FINALS[] = {
    {"iu",'q',"秋","qiu1"},{"ei",'w',"为","wei4"},{"e",'e',"鹅","e2"},{"uan",'r',"软","ruan3"},
    {"ue",'t',"约","yue1"},{"ve",'t',"略","lve4"},{"un",'y',"云","yun2"},{"u",'u',"书","shu1"},
    {"i",'i',"痴","chi1"},{"o",'o',"哦","o2"},{"uo",'o',"国","guo2"},{"ie",'p',"撇","pie3"},
    {"a",'a',"啊","a1"},{"ong",'s',"怂","song3"},{"iong",'s',"恿","yong3"},{"ai",'d',"待","dai4"},
    {"en",'f',"分","fen1"},{"eng",'g',"更","geng4"},{"ang",'h',"航","hang2"},{"an",'j',"安","an1"},
    {"uai",'k',"快","kuai4"},{"ing",'k',"迎","ying2"},{"iang",'l',"两","liang3"},{"uang",'l',"光","guang1"},
    {"ou",'z',"走","zou3"},{"ia",'x',"夏","xia4"},{"ua",'x',"花","hua1"},{"ao",'c',"草","cao3"},
    {"v",'v',"女","nv3"},{"ui",'v',"追","zhui1"},{"in",'b',"滨","bin1"},{"iao",'n',"鸟","niao3"},{"ian",'m',"面","mian4"}
};
static const int XIAOHE_FINALS_N = (int)(sizeof(XIAOHE_FINALS) / sizeof(XIAOHE_FINALS[0]));

static const FinalEntry ZRM_FINALS[] = {
    {"iu",'q',"六","liu4"},{"ia",'w',"家","jia1"},{"ua",'w',"花","hua1"},{"e",'e',"的","de5"},
    {"uan",'r',"关","guan1"},{"er",'r',"二","er4"},{"ue",'t',"月","yue4"},{"ve",'t',"略","lve4"},
    {"ing",'y',"明","ming2"},{"uai",'y',"快","kuai4"},{"u",'u',"书","shu1"},{"i",'i',"一","yi1"},
    {"o",'o',"波","bo1"},{"uo",'o',"国","guo2"},{"un",'p',"春","chun1"},{"a",'a',"大","da4"},
    {"ong",'s',"中","zhong1"},{"iong",'s',"熊","xiong2"},{"iang",'d',"想","xiang3"},{"uang",'d',"光","guang1"},
    {"en",'f',"人","ren2"},{"eng",'g',"生","sheng1"},{"ang",'h',"上","shang4"},{"an",'j',"三","san1"},
    {"ao",'k',"好","hao3"},{"ai",'l',"来","lai2"},{"ei",'z',"北","bei3"},{"ie",'x',"谢","xie4"},
    {"iao",'c',"小","xiao3"},{"v",'v',"女","nv3"},{"ui",'v',"水","shui3"},{"ou",'b',"走","zou3"},
    {"in",'n',"心","xin1"},{"ian",'m',"天","tian1"}
};
static const int ZRM_FINALS_N = (int)(sizeof(ZRM_FINALS) / sizeof(ZRM_FINALS[0]));

typedef struct { const char *fin; const char *code; const char *hz; const char *py; } ZeroEntry;
static const ZeroEntry ZERO_FINALS[] = {
    {"a","aa","啊","a1"},{"o","oo","哦","o2"},{"e","ee","饿","e4"},
    {"ai","ai","爱","ai4"},{"ei","ei","诶","ei1"},{"ao","ao","熬","ao2"},
    {"ou","ou","欧","ou1"},{"an","an","安","an1"},{"en","en","恩","en1"},
    {"ang","ah","昂","ang2"},{"eng","eg","鞥","eng1"},{"er","er","二","er4"}
};
static const int ZERO_FINALS_N = (int)(sizeof(ZERO_FINALS) / sizeof(ZERO_FINALS[0]));

static const char *XIAOHE_KJ_KEY[26] = {
    ['a'-'a']="啊",   ['b'-'a']="滨",   ['c'-'a']="草",   ['d'-'a']="待",   ['e'-'a']="鹅",
    ['f'-'a']="分",   ['g'-'a']="更",   ['h'-'a']="航",   ['i'-'a']="痴",   ['j'-'a']="安",
    ['k'-'a']="快迎", ['l'-'a']="两王", ['m'-'a']="面",   ['n'-'a']="鸟",   ['o'-'a']="哦",
    ['p'-'a']="撇",   ['q'-'a']="秋",   ['r'-'a']="软",   ['s'-'a']="怂恿", ['t'-'a']="特约",
    ['u'-'a']="书",   ['v'-'a']="追鱼", ['w'-'a']="为",   ['x'-'a']="夏娃", ['y'-'a']="云",
    ['z'-'a']="走"
};

static const char *XIAOHE_KOUJUE_1 = "快迎两王软草走，特约秋云为见面；";
static const char *XIAOHE_KOUJUE_2 = "夏娃怂恿书痴追，更待滨鸟分撇航。";
static const char *ZRM_KOUJUE_1    = "Q秋W家花R关二，T月Y明快P春；S中熊D想光F人G生H上J三K好L来；";
static const char *ZRM_KOUJUE_2    = "Z北X谢C小V女水B走N心M天。";

static const char *FINGER_NAMES[8] = {
    "左手小指","左手无名指","左手中指","左手食指",
    "右手食指","右手中指","右手无名指","右手小指"
};
static int key_finger(char k) {
    switch (tolower((unsigned char)k)) {
        case 'q': case 'a': case 'z': return 0;
        case 'w': case 's': case 'x': return 1;
        case 'e': case 'd': case 'c': return 2;
        case 'r': case 'f': case 'v': case 't': case 'g': case 'b': return 3;
        case 'y': case 'h': case 'n': case 'u': case 'j': case 'm': return 4;
        case 'i': case 'k': return 5;
        case 'o': case 'l': return 6;
        case 'p': return 7;
        default: return 3;
    }
}

static bool sp_encode_syll(SchemeId sc, const char *raw_py, char out[3]) {
    char py[16];
    int n = 0;
    for (int i = 0; raw_py[i] && n < 15; i++) {
        if (isalpha((unsigned char)raw_py[i])) py[n++] = (char)tolower((unsigned char)raw_py[i]);
    }
    py[n] = '\0';
    if (n == 0) return false;

    char ini = 0;
    const char *fin = py;
    if (strncmp(py, "zh", 2) == 0) { ini = 'v'; fin = py + 2; }
    else if (strncmp(py, "ch", 2) == 0) { ini = 'i'; fin = py + 2; }
    else if (strncmp(py, "sh", 2) == 0) { ini = 'u'; fin = py + 2; }
    else if (strchr("bpmfdtnlgkhjqxrzcsyw", py[0])) { ini = py[0]; fin = py + 1; }

    if (!ini) {
        for (int i = 0; i < ZERO_FINALS_N; i++) {
            if (strcmp(fin, ZERO_FINALS[i].fin) == 0) {
                out[0] = ZERO_FINALS[i].code[0];
                out[1] = ZERO_FINALS[i].code[1];
                out[2] = '\0';
                return true;
            }
        }
        return false;
    }
    const FinalEntry *tbl = (sc == SCHEME_XIAOHE) ? XIAOHE_FINALS : ZRM_FINALS;
    int cnt = (sc == SCHEME_XIAOHE) ? XIAOHE_FINALS_N : ZRM_FINALS_N;
    for (int i = 0; i < cnt; i++) {
        if (strcmp(fin, tbl[i].fin) == 0) {
            out[0] = ini;
            out[1] = tbl[i].key;
            out[2] = '\0';
            return true;
        }
    }
    return false;
}

static void sp_key_label(SchemeId sc, char k, char *out, size_t cap) {
    out[0] = '\0';
    if (k == 'v') strncat(out, "zh", cap - strlen(out) - 1);
    else if (k == 'i') strncat(out, "ch", cap - strlen(out) - 1);
    else if (k == 'u') strncat(out, "sh", cap - strlen(out) - 1);
    const FinalEntry *tbl = (sc == SCHEME_XIAOHE) ? XIAOHE_FINALS : ZRM_FINALS;
    int cnt = (sc == SCHEME_XIAOHE) ? XIAOHE_FINALS_N : ZRM_FINALS_N;
    for (int i = 0; i < cnt; i++) {
        if (tbl[i].key == k) {
            const char *f = tbl[i].fin;
            if (strcmp(f, "v") == 0) f = "ü";
            else if (strcmp(f, "ve") == 0) continue; /* already have ue */
            if (out[0]) strncat(out, "/", cap - strlen(out) - 1);
            strncat(out, f, cap - strlen(out) - 1);
        }
    }
}

/* =====================================================================
 * Hanzi / Word Data Loader (reads ../words/hanzi.js with built-in fallback)
 * ===================================================================== */
typedef struct {
    char hz[32];
    char py[48];
    char code[2][16]; /* [0]=xiaohe, [1]=zrm */
    bool is_zhchsh;
    bool is_zcs;
} HanziItem;

#define MAX_HANZI 600
#define MAX_WORDS 400
static HanziItem g_chars[MAX_HANZI];
static int g_chars_n = 0;
static HanziItem g_words[MAX_WORDS];
static int g_words_n = 0;
static HanziItem g_kj_words[32];
static int g_kj_words_n = 0;

static const char *KOUJUE_WORDS_SRC =
    "快迎kuai4ying2 两王liang3wang2 软草走ruan3cao3zou3 特约te4yue1 秋云qiu1yun2 "
    "见面jian4mian4 夏娃xia4wa2 怂恿song3yong3 书痴追shu1chi1zhui1 更待geng4dai4 "
    "滨鸟bin1niao3 分撇航fen1pie3hang2 小鹤xiao3he4 双拼shuang1pin1";

static const char *FALLBACK_CHARS_SRC =
    "中zhong1 国guo2 学xue2 习xi2 天tian1 光guang1 明ming2 春chun1 秋qiu1 云yun2 "
    "书shu1 痴chi1 追zhui1 软ruan3 草cao3 走zou3 鸟niao3 面mian4 花hua1 水shui3 "
    "山shan1 风feng1 雪xue3 月yue4 爱ai4 安an1 昂ang2 二er4 女nv3 绿lv4 小xiao3 鹤he4";

static const char *FALLBACK_WORDS_SRC =
    "中国zhong1guo2 小鹤xiao3he4 双拼shuang1pin1 学习xue2xi2 电脑dian4nao3 键盘jian4pan2 "
    "光明guang1ming2 春天chun1tian1 美丽mei3li4 快乐kuai4le4 朋友peng2you3 图书馆tu2shu1guan3";

static void parse_hanzi_block(const char *src, HanziItem *arr, int *cnt, int max_n) {
    const char *p = src;
    while (*p && *cnt < max_n) {
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p) break;
        const char *tok_start = p;
        while (*p && !isspace((unsigned char)*p)) p++;
        size_t tlen = (size_t)(p - tok_start);
        if (tlen < 3 || tlen > 60) continue;

        /* Split Chinese prefix and ASCII pinyin suffix */
        size_t split = 0;
        while (split < tlen && (unsigned char)tok_start[split] >= 0x80) split++;
        if (split == 0 || split == tlen) continue;
        if (split >= sizeof(arr[0].hz)) continue;

        HanziItem it;
        memset(&it, 0, sizeof(it));
        memcpy(it.hz, tok_start, split);
        it.hz[split] = '\0';

        /* Parse syllables separated by digits 1-5 */
        const char *q = tok_start + split;
        const char *end = tok_start + tlen;
        bool ok = true;
        int syll_idx = 0;
        while (q < end) {
            char syll[16];
            int sn = 0;
            while (q < end && isalpha((unsigned char)*q) && sn < 15) syll[sn++] = *q++;
            char tone = '5';
            if (q < end && *q >= '1' && *q <= '5') tone = *q++;
            syll[sn] = '\0';
            if (sn == 0) { ok = false; break; }
            if (syll_idx == 0) {
                if (strncmp(syll,"zh",2)==0 || strncmp(syll,"ch",2)==0 || strncmp(syll,"sh",2)==0)
                    it.is_zhchsh = true;
                else if (syll[0]=='z' || syll[0]=='c' || syll[0]=='s')
                    it.is_zcs = true;
            }
            if (it.py[0]) strncat(it.py, " ", sizeof(it.py) - strlen(it.py) - 1);
            strncat(it.py, syll, sizeof(it.py) - strlen(it.py) - 1);
            (void)tone;

            char c0[3], c1[3];
            if (!sp_encode_syll(SCHEME_XIAOHE, syll, c0) || !sp_encode_syll(SCHEME_ZRM, syll, c1)) {
                ok = false; break;
            }
            strncat(it.code[0], c0, sizeof(it.code[0]) - strlen(it.code[0]) - 1);
            strncat(it.code[1], c1, sizeof(it.code[1]) - strlen(it.code[1]) - 1);
            syll_idx++;
        }
        if (ok && syll_idx > 0) arr[(*cnt)++] = it;
    }
}

static void load_hanzi_data(void) {
    parse_hanzi_block(KOUJUE_WORDS_SRC, g_kj_words, &g_kj_words_n, 32);

    const char *paths[] = { "words/hanzi.js", "../words/hanzi.js", "../../words/hanzi.js" };
    FILE *fp = NULL;
    for (int i = 0; i < 3 && !fp; i++) fp = fopen(paths[i], "rb");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        long sz = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        if (sz > 0 && sz < 1024 * 1024) {
            char *txt = malloc((size_t)sz + 1);
            if (txt) {
                size_t rd = fread(txt, 1, (size_t)sz, fp);
                txt[rd] = '\0';
                char *cpos = strstr(txt, "chars:");
                if (cpos) {
                    char *q1 = strchr(cpos, '`');
                    char *q2 = q1 ? strchr(q1 + 1, '`') : NULL;
                    if (q1 && q2) { *q2 = '\0'; parse_hanzi_block(q1 + 1, g_chars, &g_chars_n, MAX_HANZI); *q2 = '`'; }
                }
                char *wpos = strstr(txt, "words:");
                if (wpos) {
                    char *q1 = strchr(wpos, '`');
                    char *q2 = q1 ? strchr(q1 + 1, '`') : NULL;
                    if (q1 && q2) { *q2 = '\0'; parse_hanzi_block(q1 + 1, g_words, &g_words_n, MAX_WORDS); *q2 = '`'; }
                }
                free(txt);
            }
        }
        fclose(fp);
    }
    if (g_chars_n == 0) parse_hanzi_block(FALLBACK_CHARS_SRC, g_chars, &g_chars_n, MAX_HANZI);
    if (g_words_n == 0) parse_hanzi_block(FALLBACK_WORDS_SRC, g_words, &g_words_n, MAX_WORDS);
}

/* =====================================================================
 * Game State, Lessons, Falling Targets & FX
 * ===================================================================== */
typedef enum { ST_MENU, ST_PLAY, ST_PAUSE, ST_OVER, ST_REF } GameState;

typedef struct {
    const char *name;
    const char *desc;
    int kind;   /* 0=kj_finals 1=top 2=mid 3=bot 4=all_fin 5=zhchsh 6=zero 7=kj_words 8=hanzi 9=words 10=mix 11=letters */
    int count;
} Lesson;

static const Lesson LESSONS[] = {
    {"口诀助记 · 韵母", "边看口诀字边记 26 键韵母",               0,  36},
    {"韵母 · 上排",     "Q W E R T Y U I O P 韵母",               1,  36},
    {"韵母 · 中排",     "A S D F G H J K L 韵母",                 2,  36},
    {"韵母 · 下排",     "Z X C V B N M 韵母",                     3,  32},
    {"韵母 · 全部",     "全部韵母混合训练",                        4,  45},
    {"声母 zh ch sh",   "zh->V  ch->I  sh->U（含 z/c/s 对照）",    5,  36},
    {"零声母",          "aa oo ee ai an ah eg er...",              6,  28},
    {"口诀词语连打",    "快迎 两王 软草走 特约 秋云 书痴追...",     7,  32},
    {"常用汉字",        "看字打双拼 · 两键一字",                   8,  50},
    {"常用词语",        "两字 / 三字词连打",                       9,  40},
    {"综合挑战",        "韵母 + 汉字 + 词语混合",                 10,  60},
    {"字母指法 · 全键", "26 个英文字母盲打练习",                  11,  45},
};
static const int LESSONS_N = (int)(sizeof(LESSONS) / sizeof(LESSONS[0]));

typedef struct {
    bool active;
    char display[36];
    char code[20];
    char sub[64];
    char tts[36];
    double x, y, vy, born;
    int color; /* ANSI color code 31..36, 91..96 */
} Target;

typedef struct {
    bool active;
    double x, y, vx, vy, life;
    char ch;
    int color;
} Spark;

typedef struct {
    bool active;
    double x, y, life;
    char text[48];
    int color;
} FloatTxt;

#define MAX_TARGETS 12
#define MAX_SPARKS  96
#define MAX_FLOATS  16

static GameState g_state = ST_MENU;
static GameState g_ref_prev = ST_MENU;
static SchemeId g_scheme = SCHEME_XIAOHE;
static int g_lesson_idx = 0;
static int g_diff = 1;       /* 0=轻松 1=普通 2=困难 */
static int g_hint_mode = 1;  /* 0=总是 1=延迟1.2s 2=不提示 */
static bool g_practice = false;
static bool g_show_kb = true;

static Target g_targets[MAX_TARGETS];
static Spark g_sparks[MAX_SPARKS];
static FloatTxt g_floats[MAX_FLOATS];

static int g_target_idx = -1;
static char g_typed[24] = "";
static int g_score = 0, g_lives = 5, g_level = 1, g_combo = 0, g_max_combo = 0;
static int g_hits = 0, g_misses = 0, g_keys = 0, g_bad_keys = 0, g_correct_chars = 0;
static int g_spawned = 0, g_level_hits = 0;
static double g_time = 0, g_spawn_t = 0;
static char g_hint_key = 0;
static double g_hint_since = 0;
static bool g_hint_force = false;
static bool g_hint_vis = false;
static char g_flash_key = 0;
static bool g_flash_ok = true;
static double g_flash_until = 0;
static double g_beam_until = 0, g_beam_x = 0, g_beam_y = 0;
static int g_beam_color = 96;
static char g_last_code[20] = "";
static bool g_win = false;

/* FPS tracking */
static int g_fps = 60, g_fps_frames = 0;
static double g_fps_last = 0, g_frame_ms = 16.7;

static const int TARGET_COLORS[6] = { 96, 95, 93, 92, 94, 33 };
static int play_bottom(void) {
    if (!g_show_kb) return H - 3;
    return H - 10; /* leaves room for mnemonic + 3-row keyboard + status bar */
}

static void add_spark(double x, double y, int color, int n) {
    static const char glyphs[] = "*+.'";
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < MAX_SPARKS; i++) {
            if (!g_sparks[i].active) {
                double ang = ((double)rand() / RAND_MAX) * 6.283185;
                double spd = 6.0 + ((double)rand() / RAND_MAX) * 22.0;
                g_sparks[i] = (Spark){
                    .active = true, .x = x, .y = y,
                    .vx = cos(ang) * spd, .vy = sin(ang) * spd * 0.55 - 4.0,
                    .life = 0.35 + ((double)rand() / RAND_MAX) * 0.4,
                    .ch = glyphs[rand() % 4], .color = color
                };
                break;
            }
        }
    }
}

static void add_float(double x, double y, const char *txt, int color) {
    for (int i = 0; i < MAX_FLOATS; i++) {
        if (!g_floats[i].active) {
            g_floats[i].active = true;
            g_floats[i].x = x; g_floats[i].y = y; g_floats[i].life = 1.0;
            g_floats[i].color = color;
            snprintf(g_floats[i].text, sizeof(g_floats[i].text), "%s", txt);
            break;
        }
    }
}

static void gen_item(int kind, Target *t) {
    memset(t, 0, sizeof(*t));
    const FinalEntry *tbl = (g_scheme == SCHEME_XIAOHE) ? XIAOHE_FINALS : ZRM_FINALS;
    int cnt = (g_scheme == SCHEME_XIAOHE) ? XIAOHE_FINALS_N : ZRM_FINALS_N;

    if (kind == 10) {
        int r = rand() % 3;
        kind = (r == 0) ? 4 : (r == 1 ? 8 : 9);
    }

    if (kind >= 0 && kind <= 4) {
        const char *row = (kind == 1) ? "qwertyuiop" :
                          (kind == 2) ? "asdfghjkl" :
                          (kind == 3) ? "zxcvbnm" : "qwertyuiopasdfghjklzxcvbnm";
        int idxs[40], n = 0;
        for (int i = 0; i < cnt; i++) if (strchr(row, tbl[i].key)) idxs[n++] = i;
        const FinalEntry *f = &tbl[idxs[rand() % n]];
        snprintf(t->display, sizeof(t->display), "%s",
                 strcmp(f->fin,"v")==0 ? "ü" : (strcmp(f->fin,"ve")==0 ? "üe" : f->fin));
        t->code[0] = f->key; t->code[1] = '\0';
        const char *kj = (g_scheme == SCHEME_XIAOHE) ? XIAOHE_KJ_KEY[f->key - 'a'] : NULL;
        if ((kind == 0 || kind <= 3) && kj)
            snprintf(t->sub, sizeof(t->sub), "%s · 口诀「%s」", f->ex_hz, kj);
        else
            snprintf(t->sub, sizeof(t->sub), "%s %s", f->ex_hz, f->ex_py);
        snprintf(t->tts, sizeof(t->tts), "%s", f->ex_hz);
    } else if (kind == 5) {
        int idxs[MAX_HANZI], n = 0;
        bool want_zh = (rand() % 3) != 0;
        for (int i = 0; i < g_chars_n; i++) {
            if ((want_zh && g_chars[i].is_zhchsh) || (!want_zh && g_chars[i].is_zcs)) idxs[n++] = i;
        }
        const HanziItem *h = (n > 0) ? &g_chars[idxs[rand() % n]] : &g_chars[rand() % g_chars_n];
        snprintf(t->display, sizeof(t->display), "%s", h->hz);
        snprintf(t->code, sizeof(t->code), "%s", h->code[g_scheme]);
        snprintf(t->sub, sizeof(t->sub), "%s", h->py);
        snprintf(t->tts, sizeof(t->tts), "%s", h->hz);
    } else if (kind == 6) {
        const ZeroEntry *z = &ZERO_FINALS[rand() % ZERO_FINALS_N];
        snprintf(t->display, sizeof(t->display), "%s", z->fin);
        snprintf(t->code, sizeof(t->code), "%s", z->code);
        snprintf(t->sub, sizeof(t->sub), "%s · 零声母", z->hz);
        snprintf(t->tts, sizeof(t->tts), "%s", z->hz);
    } else if (kind == 7) {
        const HanziItem *h = &g_kj_words[rand() % g_kj_words_n];
        snprintf(t->display, sizeof(t->display), "%s", h->hz);
        snprintf(t->code, sizeof(t->code), "%s", h->code[g_scheme]);
        snprintf(t->sub, sizeof(t->sub), "%s", h->py);
        snprintf(t->tts, sizeof(t->tts), "%s", h->hz);
    } else if (kind == 8) {
        const HanziItem *h = &g_chars[rand() % g_chars_n];
        snprintf(t->display, sizeof(t->display), "%s", h->hz);
        snprintf(t->code, sizeof(t->code), "%s", h->code[g_scheme]);
        snprintf(t->sub, sizeof(t->sub), "%s", h->py);
        snprintf(t->tts, sizeof(t->tts), "%s", h->hz);
    } else if (kind == 9) {
        const HanziItem *h = &g_words[rand() % g_words_n];
        snprintf(t->display, sizeof(t->display), "%s", h->hz);
        snprintf(t->code, sizeof(t->code), "%s", h->code[g_scheme]);
        snprintf(t->sub, sizeof(t->sub), "%s", h->py);
        snprintf(t->tts, sizeof(t->tts), "%s", h->hz);
    } else {
        char c = (char)('a' + rand() % 26);
        t->display[0] = (char)toupper((unsigned char)c); t->display[1] = '\0';
        t->code[0] = c; t->code[1] = '\0';
        snprintf(t->sub, sizeof(t->sub), "%s", FINGER_NAMES[key_finger(c)]);
    }
}

static void game_start(void) {
    memset(g_targets, 0, sizeof(g_targets));
    memset(g_sparks, 0, sizeof(g_sparks));
    memset(g_floats, 0, sizeof(g_floats));
    g_target_idx = -1; g_typed[0] = '\0';
    g_score = 0; g_lives = 5; g_level = 1; g_combo = 0; g_max_combo = 0;
    g_hits = 0; g_misses = 0; g_keys = 0; g_bad_keys = 0; g_correct_chars = 0;
    g_spawned = 0; g_level_hits = 0; g_time = 0; g_spawn_t = 0.25;
    g_hint_key = 0; g_hint_since = 0; g_hint_force = false; g_hint_vis = false;
    g_last_code[0] = '\0'; g_win = false;
    g_state = ST_PLAY;
}

static int active_targets_count(void) {
    int c = 0;
    for (int i = 0; i < MAX_TARGETS; i++) if (g_targets[i].active) c++;
    return c;
}

static int lowest_target(void) {
    int best = -1;
    for (int i = 0; i < MAX_TARGETS; i++) {
        if (g_targets[i].active && (best < 0 || g_targets[i].y > g_targets[best].y)) best = i;
    }
    return best;
}

static void spawn_target(void) {
    int slot = -1;
    for (int i = 0; i < MAX_TARGETS; i++) if (!g_targets[i].active) { slot = i; break; }
    if (slot < 0) return;

    Target t;
    for (int tries = 0; tries < 8; tries++) {
        gen_item(LESSONS[g_lesson_idx].kind, &t);
        bool dup = (strcmp(t.code, g_last_code) == 0);
        for (int i = 0; i < MAX_TARGETS && !dup; i++)
            if (g_targets[i].active && strcmp(g_targets[i].code, t.code) == 0) dup = true;
        if (!dup) break;
    }
    snprintf(g_last_code, sizeof(g_last_code), "%s", t.code);

    static const double base_spd[3] = { 1.8, 2.7, 3.9 };
    double spd = base_spd[g_diff] * (1.0 + (g_level - 1) * 0.12) * (0.85 + 0.3 * ((double)rand() / RAND_MAX));
    if (g_practice) spd *= 0.65;

    int tw = utf8_width(t.display);
    int subw = utf8_width(t.sub);
    int boxw = (tw > subw ? tw : subw) + 4;
    if (boxw < 10) boxw = 10;
    int minx = boxw / 2 + 2;
    int maxx = W - boxw / 2 - 2;
    if (maxx <= minx) maxx = minx + 1;

    double x = minx + rand() % (maxx - minx + 1);
    for (int tries = 0; tries < 10; tries++) {
        double cx = minx + rand() % (maxx - minx + 1);
        bool clash = false;
        for (int i = 0; i < MAX_TARGETS; i++) {
            if (g_targets[i].active && g_targets[i].y < 7.0 && fabs(g_targets[i].x - cx) < boxw + 2) {
                clash = true; break;
            }
        }
        x = cx;
        if (!clash) break;
    }

    t.active = true;
    t.x = x;
    t.y = 3.0;
    t.vy = spd;
    t.born = g_time;
    t.color = TARGET_COLORS[rand() % 6];
    g_targets[slot] = t;
    g_spawned++;
}

static void on_hit(int idx) {
    Target w = g_targets[idx];
    g_targets[idx].active = false;
    g_target_idx = -1;
    g_typed[0] = '\0';
    g_combo++;
    if (g_combo > g_max_combo) g_max_combo = g_combo;
    g_hits++;
    g_level_hits++;

    double mult = 1.0 + (g_combo / 5) * 0.5;
    int pts = (int)round(((int)strlen(w.code) * 10 + fmax(0.0, 50.0 - (g_time - w.born) * 5.0)) * mult);
    g_score += pts;

    g_beam_x = w.x; g_beam_y = w.y; g_beam_color = w.color; g_beam_until = g_time + 0.14;
    add_spark(w.x, w.y, w.color, 18);
    char msg[48];
    snprintf(msg, sizeof(msg), "+%d  %s=%s", pts, w.display, w.code);
    add_float(w.x, w.y, msg, 93);
    if (w.tts[0]) tts_speak(w.tts);

    if (g_level_hits >= 10) {
        g_level_hits = 0;
        g_level++;
        snprintf(msg, sizeof(msg), "LEVEL %d!", g_level);
        add_float(W / 2.0, play_bottom() * 0.4, msg, 96);
    }
}

static void on_miss(int idx) {
    Target w = g_targets[idx];
    g_targets[idx].active = false;
    if (g_target_idx == idx) { g_target_idx = -1; g_typed[0] = '\0'; }
    if (!g_practice) g_lives--;
    g_misses++;
    g_combo = 0;
    add_spark(w.x, play_bottom() - 1, 91, 14);
    char msg[48];
    snprintf(msg, sizeof(msg), "MISS %s=%s", w.display, w.code);
    add_float(w.x, play_bottom() - 2, msg, 91);
    if (g_lives <= 0) {
        g_win = false;
        g_state = ST_OVER;
        tts_stop();
    }
}

static void handle_char(char ch) {
    g_keys++;
    int t = g_target_idx;
    if (t < 0 || !g_targets[t].active) {
        int best = -1;
        for (int i = 0; i < MAX_TARGETS; i++) {
            if (g_targets[i].active && g_targets[i].code[0] == ch) {
                if (best < 0 || g_targets[i].y > g_targets[best].y) best = i;
            }
        }
        if (best >= 0) t = g_target_idx = best;
    }
    size_t tlen = strlen(g_typed);
    if (t >= 0 && g_targets[t].code[tlen] == ch) {
        if (tlen + 1 < sizeof(g_typed)) { g_typed[tlen] = ch; g_typed[tlen + 1] = '\0'; }
        g_correct_chars++;
        g_hint_force = false;
        g_flash_key = ch; g_flash_ok = true; g_flash_until = g_time + 0.14;
        if (strcmp(g_typed, g_targets[t].code) == 0) on_hit(t);
    } else {
        g_bad_keys++;
        g_combo = 0;
        g_hint_force = true;
        g_flash_key = ch; g_flash_ok = false; g_flash_until = g_time + 0.25;
    }
}

static void game_update(double dt) {
    g_time += dt;
    static const double base_int[3] = { 2.8, 2.1, 1.5 };
    static const int base_max[3] = { 4, 5, 7 };

    g_spawn_t -= dt;
    int total = LESSONS[g_lesson_idx].count;
    if (g_spawned < total && g_spawn_t <= 0 && active_targets_count() < base_max[g_diff]) {
        spawn_target();
        g_spawn_t = base_int[g_diff] / (1.0 + (g_level - 1) * 0.08) * (0.75 + 0.45 * ((double)rand() / RAND_MAX));
    }

    int gy = play_bottom();
    for (int i = 0; i < MAX_TARGETS; i++) {
        if (!g_targets[i].active) continue;
        g_targets[i].y += g_targets[i].vy * dt;
        if ((int)g_targets[i].y >= gy) on_miss(i);
    }

    if (g_state == ST_PLAY && g_spawned >= total && active_targets_count() == 0) {
        g_win = true;
        g_state = ST_OVER;
        tts_stop();
        return;
    }

    /* Update sparks & floats */
    for (int i = 0; i < MAX_SPARKS; i++) {
        if (!g_sparks[i].active) continue;
        g_sparks[i].vy += 26.0 * dt;
        g_sparks[i].x += g_sparks[i].vx * dt;
        g_sparks[i].y += g_sparks[i].vy * dt;
        g_sparks[i].life -= dt;
        if (g_sparks[i].life <= 0) g_sparks[i].active = false;
    }
    for (int i = 0; i < MAX_FLOATS; i++) {
        if (!g_floats[i].active) continue;
        g_floats[i].y -= 2.2 * dt;
        g_floats[i].life -= dt;
        if (g_floats[i].life <= 0) g_floats[i].active = false;
    }

    /* Hint key calculation */
    int ref = (g_target_idx >= 0 && g_targets[g_target_idx].active) ? g_target_idx : lowest_target();
    char exp_k = (ref >= 0) ? g_targets[ref].code[(ref == g_target_idx) ? strlen(g_typed) : 0] : 0;
    if (exp_k != g_hint_key) {
        g_hint_key = exp_k;
        g_hint_since = g_time;
        if (g_target_idx < 0) g_hint_force = false;
    }
    g_hint_vis = (exp_k != 0) && (g_hint_mode == 0 || (g_hint_mode == 1 && (g_hint_force || g_time - g_hint_since > 1.2)));
}

/* =====================================================================
 * Rendering
 * ===================================================================== */
static void draw_centered(Buf *b, int row, const char *ansi, const char *text) {
    int tw = utf8_width(text);
    int col = (W - tw) / 2 + 1;
    if (col < 1) col = 1;
    buf_move(b, row, col);
    if (ansi) buf_str(b, ansi);
    buf_str(b, text);
    buf_str(b, "\x1b[0m");
}

static void draw_keyboard(Buf *b, int top_row) {
    /* Mnemonic bar */
    char kjline[256];
    snprintf(kjline, sizeof(kjline), "✨ %s %s",
             g_scheme == SCHEME_XIAOHE ? XIAOHE_KOUJUE_1 : ZRM_KOUJUE_1,
             g_scheme == SCHEME_XIAOHE ? XIAOHE_KOUJUE_2 : ZRM_KOUJUE_2);
    draw_centered(b, top_row, "\x1b[33m", kjline);

    /* Hint banner */
    if (g_hint_vis && g_hint_key) {
        char lbl[32], info[128];
        sp_key_label(g_scheme, g_hint_key, lbl, sizeof(lbl));
        const char *kj = (g_scheme == SCHEME_XIAOHE && g_hint_key >= 'a' && g_hint_key <= 'z')
                         ? XIAOHE_KJ_KEY[g_hint_key - 'a'] : "";
        snprintf(info, sizeof(info), "提示: [%c] · %s · %s%s%s",
                 toupper((unsigned char)g_hint_key), FINGER_NAMES[key_finger(g_hint_key)],
                 lbl[0] ? lbl : "-", kj[0] ? " (" : "", kj[0] ? kj : "");
        if (kj[0]) strncat(info, ")", sizeof(info) - strlen(info) - 1);
        draw_centered(b, top_row + 1, "\x1b[1;93m", info);
    } else if (g_typed[0]) {
        char info[64];
        snprintf(info, sizeof(info), "已输入: %s_", g_typed);
        draw_centered(b, top_row + 1, "\x1b[1;96m", info);
    }

    static const char *ROWS[3] = { "qwertyuiop", "asdfghjkl", "zxcvbnm" };
    static const int INDENT[3] = { 0, 2, 5 };
    int cell_w = (W >= 88) ? 8 : 6;
    int kb_w = 10 * cell_w;
    int start_x = (W - kb_w) / 2 + 1;
    if (start_x < 1) start_x = 1;

    for (int r = 0; r < 3; r++) {
        int y = top_row + 3 + r * 2;
        if (y >= H) break;
        const char *ks = ROWS[r];
        for (int i = 0; ks[i]; i++) {
            char k = ks[i];
            int x = start_x + INDENT[r] + i * cell_w;
            if (x + cell_w - 1 > W) break;
            char flbl[24];
            sp_key_label(g_scheme, k, flbl, sizeof(flbl));
            /* Compact final label to fit cell */
            char short_f[12];
            snprintf(short_f, sizeof(short_f), "%.5s", flbl);

            bool is_hint = g_hint_vis && g_hint_key == k;
            bool is_flash = (g_time < g_flash_until && g_flash_key == k);
            const char *sty = "\x1b[90m";
            if (is_flash) sty = g_flash_ok ? "\x1b[1;30;42m" : "\x1b[1;97;41m";
            else if (is_hint) sty = "\x1b[1;30;43m";
            else if (k == 'f' || k == 'j') sty = "\x1b[1;96m";
            else sty = "\x1b[37m";

            buf_move(b, y, x);
            buf_str(b, sty);
            if (cell_w >= 8) buf_fmt(b, "[%c:%-4s]", toupper((unsigned char)k), short_f);
            else buf_fmt(b, "[%c%-3.3s]", toupper((unsigned char)k), short_f);
            buf_str(b, "\x1b[0m");
        }
    }
}

static void render_menu(Buf *b) {
    int y = 2;
    draw_centered(b, y++, "\x1b[1;96m", "╦ ╦╔═╗╦═╗╔╦╗  ╔═╗╔╦╗╦═╗╦╦╔═╔═╗");
    draw_centered(b, y++, "\x1b[1;95m", "║║║║ ║╠╦╝ ║║  ╚═╗ ║ ╠╦╝║╠╩╗║╣ ");
    draw_centered(b, y++, "\x1b[1;96m", "╚╩╝╚═╝╩╚══╩╝  ╚═╝ ╩ ╩╚═╩╩ ╩╚═╝  [C 终端版 · 60FPS]");
    y++;

    char bar[160];
    snprintf(bar, sizeof(bar),
             "方案[Tab]: %s   难度[←/→]: %s   提示[H]: %s   练习[P]: %s   语音[V]: %s",
             g_scheme == SCHEME_XIAOHE ? "小鹤双拼" : "自然码",
             g_diff == 0 ? "轻松" : (g_diff == 1 ? "普通" : "困难"),
             g_hint_mode == 0 ? "总是" : (g_hint_mode == 1 ? "延迟1.2s" : "关闭"),
             g_practice ? "开(不扣命)" : "关",
             g_tts_on ? "开" : "关");
    draw_centered(b, y++, "\x1b[93m", bar);

    if (g_scheme == SCHEME_XIAOHE) {
        draw_centered(b, y++, "\x1b[33m", "口诀: 快迎两王软草走，特约秋云为见面；夏娃怂恿书痴追，更待滨鸟分撇航。");
    } else {
        draw_centered(b, y++, "\x1b[33m", "自然码: zh=V ch=I sh=U  |  按 ? 查看完整键位表");
    }
    y++;

    int list_w = 58;
    int col = (W - list_w) / 2 + 1;
    if (col < 2) col = 2;
    for (int i = 0; i < LESSONS_N && y < H - 3; i++, y++) {
        buf_move(b, y, col);
        if (i == g_lesson_idx) {
            buf_fmt(b, "\x1b[1;30;46m > %2d. %-18s  %-32s \x1b[0m", i + 1, LESSONS[i].name, LESSONS[i].desc);
        } else {
            buf_fmt(b, "\x1b[37m   %2d. %-18s  \x1b[90m%-32s\x1b[0m", i + 1, LESSONS[i].name, LESSONS[i].desc);
        }
    }

    char foot[160];
    snprintf(foot, sizeof(foot),
             "↑/↓ 选课  Enter 开始  Tab 切方案  ←/→ 难度  H 提示  P 练习  V 语音  ? 键位表  Q 退出  |  词库:%d字/%d词",
             g_chars_n, g_words_n);
    draw_centered(b, H - 1, "\x1b[90m", foot);
}

static void render_ref(Buf *b) {
    int y = 2;
    draw_centered(b, y++, "\x1b[1;96m",
                  g_scheme == SCHEME_XIAOHE ? "=== 小鹤双拼 键位表 & 口诀 ===" : "=== 自然码双拼 键位表 ===");
    y++;
    draw_centered(b, y++, "\x1b[1;93m", g_scheme == SCHEME_XIAOHE ? XIAOHE_KOUJUE_1 : ZRM_KOUJUE_1);
    draw_centered(b, y++, "\x1b[1;93m", g_scheme == SCHEME_XIAOHE ? XIAOHE_KOUJUE_2 : ZRM_KOUJUE_2);
    y++;
    draw_centered(b, y++, "\x1b[37m", "声母特例: zh -> V   ch -> I   sh -> U   |   零声母: aa oo ee / ai an ao ei en er ou / ang->ah eng->eg");
    y++;

    const char *keys = "qwertyuiopasdfghjklzxcvbnm";
    int cols = 4;
    int cell = 22;
    int sx = (W - cols * cell) / 2 + 1;
    if (sx < 2) sx = 2;
    for (int i = 0; i < 26; i++) {
        int r = i / cols, c = i % cols;
        if (y + r >= H - 3) break;
        char k = keys[i];
        char lbl[24];
        sp_key_label(g_scheme, k, lbl, sizeof(lbl));
        const char *kj = (g_scheme == SCHEME_XIAOHE) ? XIAOHE_KJ_KEY[k - 'a'] : "";
        buf_move(b, y + r, sx + c * cell);
        buf_fmt(b, "\x1b[1;96m%c\x1b[0m %-10s \x1b[93m%s\x1b[0m",
                toupper((unsigned char)k), lbl[0] ? lbl : "-", kj);
    }
    draw_centered(b, H - 2, "\x1b[90m", "例: 小鹤=xnhe  双拼=ulpb  中国=vsgo  学习=xtxi  春天=iytm  光明=glmk  |  按任意键返回");
}

static void render_play(Buf *b) {
    /* Top HUD */
    int acc = g_keys ? (int)round((double)(g_keys - g_bad_keys) / g_keys * 100.0) : 100;
    int wpm = (g_time > 3.0) ? (int)round((g_correct_chars / 5.0) / (g_time / 60.0)) : 0;
    buf_move(b, 1, 2);
    buf_fmt(b, "\x1b[1;96mSCORE %d\x1b[0m  \x1b[93mLV.%d\x1b[0m  \x1b[92mACC %d%%\x1b[0m  \x1b[37m%d WPM\x1b[0m",
            g_score, g_level, acc, wpm);

    char mid[96];
    snprintf(mid, sizeof(mid), "%s · %s (%d/%d)",
             g_scheme == SCHEME_XIAOHE ? "小鹤" : "自然码",
             LESSONS[g_lesson_idx].name, g_hits, LESSONS[g_lesson_idx].count);
    draw_centered(b, 1, "\x1b[1;37m", mid);

    char right[64];
    if (g_practice) snprintf(right, sizeof(right), "练习模式  %dFPS(%.1fms)", g_fps, g_frame_ms);
    else snprintf(right, sizeof(right), "HP:%d/5  %dFPS(%.1fms)", g_lives, g_fps, g_frame_ms);
    int rcol = W - utf8_width(right);
    if (rcol > 1) { buf_move(b, 1, rcol); buf_fmt(b, "\x1b[95m%s\x1b[0m", right); }

    /* Progress line */
    int total = LESSONS[g_lesson_idx].count;
    int fill = total > 0 ? (g_hits * W) / total : 0;
    buf_move(b, 2, 1);
    buf_str(b, "\x1b[96m");
    for (int x = 0; x < W; x++) {
        if (x == fill) buf_str(b, "\x1b[90m");
        buf_str(b, "─");
    }
    buf_str(b, "\x1b[0m");

    int gy = play_bottom();

    /* Laser beam */
    if (g_time < g_beam_until) {
        int x0 = W / 2, y0 = gy - 1, x1 = (int)g_beam_x, y1 = (int)g_beam_y;
        int steps = abs(y0 - y1);
        if (steps < 1) steps = 1;
        buf_fmt(b, "\x1b[1;%dm", g_beam_color);
        for (int s = 1; s < steps; s++) {
            int px = x0 + (x1 - x0) * s / steps;
            int py = y0 + (y1 - y0) * s / steps;
            if (py > 2 && py < gy && px >= 1 && px <= W) {
                buf_move(b, py, px);
                buf_str(b, (x1 < x0 - 3) ? "\\" : (x1 > x0 + 3 ? "/" : "|"));
            }
        }
        buf_str(b, "\x1b[0m");
    }

    /* Sparks */
    for (int i = 0; i < MAX_SPARKS; i++) {
        if (!g_sparks[i].active) continue;
        int sx = (int)g_sparks[i].x, sy = (int)g_sparks[i].y;
        if (sy > 2 && sy < gy && sx >= 1 && sx <= W) {
            buf_move(b, sy, sx);
            buf_fmt(b, "\x1b[%dm%c\x1b[0m", g_sparks[i].color, g_sparks[i].ch);
        }
    }

    /* Falling targets */
    int low = lowest_target();
    for (int i = 0; i < MAX_TARGETS; i++) {
        if (!g_targets[i].active) continue;
        Target *w = &g_targets[i];
        bool isT = (i == g_target_idx);
        bool danger = (gy - w->y) < 4.0;
        int col_c = danger ? 91 : w->color;
        int ry = (int)w->y;

        /* Display line */
        int dw = utf8_width(w->display);
        int rx = (int)w->x - dw / 2;
        if (rx < 1) rx = 1;
        if (ry > 2 && ry < gy) {
            buf_move(b, ry, rx);
            if (isT) buf_fmt(b, "\x1b[1;97m[%s]\x1b[0m", w->display);
            else buf_fmt(b, "\x1b[1;%dm%s\x1b[0m", col_c, w->display);
        }

        /* Code progress + sub line */
        bool show_code = (g_hint_mode == 0) || (g_hint_mode == 1 && g_hint_vis && (isT || (g_target_idx < 0 && i == low)));
        if (ry + 1 > 2 && ry + 1 < gy) {
            int clen = (int)strlen(w->code);
            int subw = utf8_width(w->sub);
            int totw = clen + (subw ? subw + 1 : 0);
            int cx = (int)w->x - totw / 2;
            if (cx < 1) cx = 1;
            buf_move(b, ry + 1, cx);
            int typed_n = isT ? (int)strlen(g_typed) : 0;
            for (int k = 0; k < clen; k++) {
                if (k < typed_n) buf_fmt(b, "\x1b[1;92m%c\x1b[0m", w->code[k]);
                else if (show_code) buf_fmt(b, "\x1b[93m%c\x1b[0m", w->code[k]);
                else buf_str(b, "\x1b[90m·\x1b[0m");
            }
            if (w->sub[0]) buf_fmt(b, " \x1b[90m%s\x1b[0m", w->sub);
        }
    }

    /* Floats */
    for (int i = 0; i < MAX_FLOATS; i++) {
        if (!g_floats[i].active) continue;
        int fy = (int)g_floats[i].y;
        int fx = (int)g_floats[i].x - utf8_width(g_floats[i].text) / 2;
        if (fx < 1) fx = 1;
        if (fy > 2 && fy < gy) {
            buf_move(b, fy, fx);
            buf_fmt(b, "\x1b[1;%dm%s\x1b[0m", g_floats[i].color, g_floats[i].text);
        }
    }

    /* Danger line & turret */
    buf_move(b, gy, 1);
    buf_str(b, "\x1b[95m");
    int midx = W / 2;
    for (int x = 1; x <= W; x++) {
        if (x == midx - 1) buf_str(b, "\x1b[1;96m▲▲▲\x1b[0;95m"), x += 2;
        else buf_str(b, "━");
    }
    buf_str(b, "\x1b[0m");

    /* Combo badge */
    if (g_combo >= 3) {
        char cb[32];
        snprintf(cb, sizeof(cb), "🔥 %d COMBO", g_combo);
        draw_centered(b, 3, "\x1b[1;93m", cb);
    }

    /* Virtual keyboard */
    if (g_show_kb && gy + 1 < H - 1) draw_keyboard(b, gy + 1);

    /* Bottom status bar */
    draw_centered(b, H, "\x1b[90m", "ESC 暂停  |  ? 键位/口诀  |  Backspace 退格  |  Ctrl+K 开关键盘  |  Ctrl+V 开关语音");
}

static void render_pause(Buf *b) {
    render_play(b);
    int y = H / 2 - 2;
    draw_centered(b, y++, "\x1b[1;30;46m        已暂停 PAUSED        \x1b[0m", "");
    draw_centered(b, y++, "\x1b[1;96m", "=== 已暂停 PAUSED ===");
    draw_centered(b, y++, "\x1b[37m", "按 ESC / Enter 继续  |  ? 查看键位表  |  Q 返回主菜单");
}

static void render_over(Buf *b) {
    int y = H / 2 - 5;
    if (y < 2) y = 2;
    draw_centered(b, y++, g_win ? "\x1b[1;92m" : "\x1b[1;91m",
                  g_win ? "🎉 训练完成！LESSON COMPLETE" : "💥 GAME OVER");
    y++;
    int acc = g_keys ? (int)round((double)(g_keys - g_bad_keys) / g_keys * 100.0) : 100;
    int wpm = (g_time > 3.0) ? (int)round((g_correct_chars / 5.0) / (g_time / 60.0)) : 0;
    int stars = 0;
    if (g_win) stars = (acc >= 97 && g_misses == 0) ? 3 : (acc >= 90 ? 2 : 1);
    if (g_win) {
        draw_centered(b, y++, "\x1b[1;93m", stars == 3 ? "★★★" : (stars == 2 ? "★★☆" : "★☆☆"));
    }
    char line[128];
    snprintf(line, sizeof(line), "分数: %d   击中: %d   最高连击: %d   准确率: %d%%   速度: %d WPM",
             g_score, g_hits, g_max_combo, acc, wpm);
    draw_centered(b, y++, "\x1b[1;37m", line);
    y++;
    draw_centered(b, y++, "\x1b[96m", "Enter 再来一局   |   N 下一课   |   M / ESC 返回主菜单");
}

/* =====================================================================
 * Input Reading (non-blocking)
 * ===================================================================== */
static int read_key(void) {
    unsigned char c;
    ssize_t n = read(STDIN_FILENO, &c, 1);
    if (n <= 0) return -1;
    if (c == 0x1b) {
        /* Check for arrow key escape sequence */
        fd_set fds;
        struct timeval tv = { 0, 15000 };
        FD_ZERO(&fds); FD_SET(STDIN_FILENO, &fds);
        if (select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) > 0) {
            unsigned char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) == 1 && seq[0] == '[') {
                if (read(STDIN_FILENO, &seq[1], 1) == 1) {
                    if (seq[1] == 'A') return 1001; /* Up */
                    if (seq[1] == 'B') return 1002; /* Down */
                    if (seq[1] == 'C') return 1003; /* Right */
                    if (seq[1] == 'D') return 1004; /* Left */
                }
            }
        }
        return 27; /* Plain ESC */
    }
    return c;
}

int main(void) {
    srand((unsigned int)time(NULL));
    load_hanzi_data();
    term_enter();
    term_size();

    Buf fb;
    buf_init(&fb, 65536);

    double last = now_sec();
    g_fps_last = last;

    while (!g_quit) {
        if (g_resized) term_size();
        tts_reap();

        /* Drain all queued keys */
        int k;
        while ((k = read_key()) != -1) {
            if (k == 3) { g_quit = 1; break; } /* Ctrl-C */
            if (g_state == ST_REF) {
                g_state = g_ref_prev;
                continue;
            }
            if (g_state == ST_MENU) {
                if (k == 1001 || k == 'k') g_lesson_idx = (g_lesson_idx - 1 + LESSONS_N) % LESSONS_N;
                else if (k == 1002 || k == 'j') g_lesson_idx = (g_lesson_idx + 1) % LESSONS_N;
                else if (k == 1003) g_diff = (g_diff + 1) % 3;
                else if (k == 1004) g_diff = (g_diff + 2) % 3;
                else if (k == '\t') g_scheme = (g_scheme == SCHEME_XIAOHE) ? SCHEME_ZRM : SCHEME_XIAOHE;
                else if (k == 'h' || k == 'H') g_hint_mode = (g_hint_mode + 1) % 3;
                else if (k == 'p' || k == 'P') g_practice = !g_practice;
                else if (k == 'v' || k == 'V') g_tts_on = !g_tts_on;
                else if (k == '?') { g_ref_prev = ST_MENU; g_state = ST_REF; }
                else if (k == '\r' || k == '\n' || k == ' ') game_start();
                else if (k == 'q' || k == 'Q' || k == 27) g_quit = 1;
            } else if (g_state == ST_PLAY) {
                if (k == 27) { g_state = ST_PAUSE; tts_stop(); }
                else if (k == '?') { g_ref_prev = ST_PLAY; g_state = ST_REF; }
                else if (k == 11) g_show_kb = !g_show_kb; /* Ctrl+K */
                else if (k == 22) g_tts_on = !g_tts_on;   /* Ctrl+V */
                else if (k == 127 || k == 8) {
                    size_t n = strlen(g_typed);
                    if (n > 0) { g_typed[n - 1] = '\0'; if (n == 1) g_target_idx = -1; }
                } else if (k >= 'a' && k <= 'z') handle_char((char)k);
                else if (k >= 'A' && k <= 'Z') handle_char((char)tolower(k));
            } else if (g_state == ST_PAUSE) {
                if (k == 27 || k == '\r' || k == '\n') g_state = ST_PLAY;
                else if (k == '?') { g_ref_prev = ST_PAUSE; g_state = ST_REF; }
                else if (k == 'q' || k == 'Q' || k == 'm' || k == 'M') g_state = ST_MENU;
            } else if (g_state == ST_OVER) {
                if (k == '\r' || k == '\n') game_start();
                else if (k == 'n' || k == 'N') { g_lesson_idx = (g_lesson_idx + 1) % LESSONS_N; game_start(); }
                else if (k == 'm' || k == 'M' || k == 'q' || k == 'Q' || k == 27) g_state = ST_MENU;
            }
        }

        double now = now_sec();
        double dt = now - last;
        last = now;
        g_frame_ms = dt * 1000.0;
        if (dt > 0.05) dt = 0.05;

        g_fps_frames++;
        if (now - g_fps_last >= 0.5) {
            g_fps = (int)round(g_fps_frames / (now - g_fps_last));
            g_fps_frames = 0;
            g_fps_last = now;
        }

        if (g_state == ST_PLAY) game_update(dt);

        /* Render full frame into single buffer */
        buf_clear(&fb);
        buf_str(&fb, "\x1b[?2026h\x1b[H\x1b[2J");
        if (g_state == ST_MENU) render_menu(&fb);
        else if (g_state == ST_REF) render_ref(&fb);
        else if (g_state == ST_PLAY) render_play(&fb);
        else if (g_state == ST_PAUSE) render_pause(&fb);
        else if (g_state == ST_OVER) render_over(&fb);
        buf_str(&fb, "\x1b[?2026l");

        if (write(STDOUT_FILENO, fb.data, fb.len) < 0) {}

        /* Pace to ~60 FPS */
        double elapsed = now_sec() - now;
        double wait = (1.0 / 60.0) - elapsed;
        if (wait > 0.001) {
            struct timespec sl = { 0, (long)(wait * 1e9) };
            nanosleep(&sl, NULL);
        }
    }

    tts_stop();
    free(fb.data);
    term_restore();
    return 0;
}
