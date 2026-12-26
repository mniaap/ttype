#ifndef TTYPE_WORDS_H
#define TTYPE_WORDS_H

#include <stddef.h>

static const char *const COMMON_WORDS[] = {
    "the", "be", "to", "of", "and", "a", "in", "that", "have", "it",
    "for", "not", "on", "with", "as", "you", "do", "at", "this", "but",
    "by", "from", "they", "we", "say", "her", "she", "or", "an", "will",
    "my", "one", "all", "would", "there", "their", "what", "so", "up", "out",
    "if", "about", "who", "get", "which", "go", "me", "when", "make", "can",
    "like", "time", "no", "just", "him", "know", "take", "people", "into", "year",
    "your", "good", "some", "could", "them", "see", "other", "than", "then", "now",
    "look", "only", "come", "its", "over", "think", "also", "back", "after", "use",
    "two", "how", "our", "work", "first", "well", "way", "even", "new", "want",
    "because", "any", "these", "give", "day", "most", "us", "code", "linux", "shell",
    "pipe", "file", "fast", "type", "byte", "node", "line", "port", "host", "sync",
    "loop", "call", "read", "send", "wait", "mode", "text", "word", "term", "font",
    "dark", "calm", "zero", "pure", "lean", "build", "stack", "frame", "pulse", "speed",
    "match", "skill", "focus", "quiet", "clean", "sharp", "track", "clock", "score", "flow",
    "press", "space", "enter", "shift", "flush", "block", "queue", "parse", "write", "debug",
    "river", "stone", "light", "sound", "cloud", "spark", "drift", "trail", "grain", "field",
    "amber", "frost", "metal", "paper", "glass", "wheel", "brush", "chord", "tempo", "rhythm",
    "signal", "window", "cursor", "buffer", "socket", "stream", "thread", "memory", "kernel", "branch",
    "commit", "matrix", "vector", "binary", "syntax", "method", "module", "packet", "client", "server",
    "system", "device", "prompt", "render", "scroll", "toggle", "output", "return", "static", "struct",
    "forest", "silver", "bridge", "planet", "garden", "mirror", "winter", "summer", "harbor", "shadow",
    "bright", "simple", "steady", "gentle", "smooth", "quick", "brown", "clear", "while", "where",
    "before", "change", "follow", "answer", "around", "always", "become", "better", "during", "every",
    "friend", "ground", "happen", "inside", "letter", "little", "matter", "moment", "moving", "number",
    "open", "person", "place", "point", "power", "public", "reason", "right", "second", "small",
    "start", "state", "still", "story", "study", "table", "thing", "under", "value", "water",
    "world", "young", "extra", "exact", "zebra", "quartz", "oxygen", "puzzle", "jigsaw", "zephyr",
    "liquid", "symbol", "syntax", "quartz", "rhyme", "glyph", "crypt", "index", "proxy", "queue"
};

static const size_t COMMON_WORDS_COUNT = sizeof(COMMON_WORDS) / sizeof(COMMON_WORDS[0]);

static const char *const QUOTES[] = {
    "Simplicity is the ultimate sophistication.",
    "Talk is cheap. Show me the code.",
    "First, solve the problem. Then, write the code.",
    "Programs must be written for people to read, and only incidentally for machines to execute.",
    "Premature optimization is the root of all evil.",
    "The only way to go fast is to go well.",
    "Any fool can write code that a computer can understand. Good programmers write code that humans can understand.",
    "Calm minds move faster than hurried hands; accuracy builds speed far more reliably than rushing ever will.",
    "Small, sharp tools that do one job well stay useful long after complex frameworks have been replaced.",
    "A habit practiced quietly every day compounds faster than bursts of motivation once a month."
};

static const size_t QUOTES_COUNT = sizeof(QUOTES) / sizeof(QUOTES[0]);

/* Code snippets grouped by language: 0=c, 1=py, 2=js, 3=rs, 4=sh */
static const char *const CODE_C[] = {
    "int sum(const int *a, size_t n) { int s = 0; for (size_t i = 0; i < n; i++) s += a[i]; return s; }",
    "if (fd < 0) { perror(\"open\"); return -1; } ssize_t r = read(fd, buf, sizeof(buf));",
    "struct Node { int val; struct Node *next; }; void free_list(struct Node *h);",
    "for (int i = 0; i < count; i++) { printf(\"%d: %s\\n\", i, items[i]); }"
};

static const char *const CODE_PY[] = {
    "def fib(n):\n    a, b = 0, 1\n    for _ in range(n): a, b = b, a + b\n    return a",
    "squares = [x * x for x in range(10) if x % 2 == 0]",
    "with open(\"data.txt\", \"r\") as f:\n    lines = [line.strip() for line in f if line.strip()]",
    "def clamp(x, lo, hi):\n    return max(lo, min(hi, x))"
};

static const char *const CODE_JS[] = {
    "const avg = xs => xs.length ? xs.reduce((a, b) => a + b, 0) / xs.length : 0;",
    "const unique = arr => [...new Set(arr.filter(Boolean))];",
    "async function fetchJson(url) { const res = await fetch(url); return res.json(); }",
    "const byKey = items.sort((a, b) => a.name.localeCompare(b.name));"
};

static const char *const CODE_RS[] = {
    "fn clamp(x: f64, lo: f64, hi: f64) -> f64 { x.max(lo).min(hi) }",
    "let total: i32 = nums.iter().filter(|&&x| x > 0).sum();",
    "match result { Ok(val) => println!(\"{}\", val), Err(e) => eprintln!(\"err: {}\", e) }",
    "pub fn is_even(n: usize) -> bool { n % 2 == 0 }"
};

static const char *const CODE_SH[] = {
    "grep -rn \"TODO\" src/ | wc -l",
    "find . -type f -name \"*.c\" -exec wc -l {} + | sort -n",
    "tar -czf backup.tar.gz --exclude='*.o' ./project",
    "for f in *.log; do [ -s \"$f\" ] && echo \"$f\"; done"
};

#endif
