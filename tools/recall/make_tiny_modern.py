#!/usr/bin/env python3
"""Makes the test data of the bigger search model's code (proposal 0023 R7; O284), with Python's own library alone.

    make_tiny_modern.py OUT.model OUT.json

OUT.model is a ModernBERT net of chance numbers in the form in which Bekko Embedding v1 is published (GGUF 3, one byte
a number with a scale for every 32, SentencePiece's word list): 32 numbers a text, 4 layers, each piece looking at two
on either side but in the first and the last layer. OUT.json is what the net gives for some texts, worked out here in
doubles as the published description has it: the pieces, and the text's numbers. Every word is our own.
"""

import json
import math
import random
import struct
import sys

DIMS, INNER, HEADS, LAYERS, WINDOW, EVERY, TURN = 32, 32, 2, 4, 4, 3, 160000.0
EPS = 1e-5
SPACE = "\u2581"
NORMAL, UNKNOWN, CONTROL, USERS, BYTE = 1, 2, 3, 4, 6

TEXTS = [
    "The old ferryman rings.",
    "the bell, of the river",
    "ferry",
    "  the   river  bell ",
    "The river rings the old bell of the old river, the ferryman of the river rings the bell",
    "Ring \u00e9 river",
    "",
]


def pieces():
    out = [("<pad>", CONTROL), ("<eos>", CONTROL), ("<bos>", CONTROL), ("<unk>", UNKNOWN), (SPACE * 2, USERS)]
    out += [(f"<0x{b:02X}>", BYTE) for b in (0xC3, 0xA9, 0xE2)]
    # The higher a piece stands, the sooner its two halves are joined.
    out += [(p, NORMAL) for p in (
        SPACE + "t", "er", "he", SPACE + "the", "ri", "ng", "ll", SPACE + "o", SPACE + "of", "ld", SPACE + "old", "be",
        "rr", "an", "man", SPACE + "ri", "ver", SPACE + "river", "ell", SPACE + "bell", "The", "ferry", "fer", "ry",
        "rin", "ings", "ing", "river", "ry" + "man", SPACE + "rings", "th", "ferryman")]
    out += [(c, NORMAL) for c in SPACE + "abcdefghijklmnopqrstuvwxyzTRF.,"]
    return out


def half(x):
    return struct.unpack("<e", struct.pack("<e", x))[0]


def as_bytes(rows):
    """The rows as the file holds them, and the numbers that come back out of it."""
    body, back = bytearray(), []
    for row in rows:
        out = []
        for i in range(0, len(row), 32):
            block = row[i:i + 32]
            most = max(block, key=abs)
            scale = half(most / -128 if most < 0 else most / 127)
            q = [max(-128, min(127, round(v / scale))) if scale else 0 for v in block]
            body += struct.pack("<e32b", scale, *q)
            out += [scale * v for v in q]
        back.append(out)
    return bytes(body), back


def text(s):
    b = s.encode("utf-8")
    return struct.pack("<Q", len(b)) + b


def head(tokens):
    u32, f32, yes, string, array = 4, 6, 7, 8, 9
    n = len(tokens)
    a = "modern-bert."
    said = [
        ("general.architecture", string, text("modern-bert")),
        ("general.name", string, text("tiny-modern")),
        (a + "block_count", u32, struct.pack("<I", LAYERS)),
        (a + "embedding_length", u32, struct.pack("<I", DIMS)),
        (a + "feed_forward_length", u32, struct.pack("<I", INNER)),
        (a + "attention.head_count", u32, struct.pack("<I", HEADS)),
        (a + "attention.layer_norm_epsilon", f32, struct.pack("<f", EPS)),
        (a + "attention.sliding_window", u32, struct.pack("<I", WINDOW)),
        (a + "attention.sliding_window_pattern", u32, struct.pack("<I", EVERY)),
        (a + "rope.freq_base", f32, struct.pack("<f", TURN)),
        (a + "hidden_activation", string, text("gelu")),
        ("tokenizer.ggml.model", string, text("llama")),
        ("tokenizer.ggml.tokens", array, struct.pack("<IQ", string, n) + b"".join(text(p) for p, _ in tokens)),
        ("tokenizer.ggml.scores", array, struct.pack("<IQ", f32, n) + b"".join(struct.pack("<f", -i) for i in range(n))),
        ("tokenizer.ggml.token_type", array, struct.pack("<IQ", 5, n) + b"".join(struct.pack("<i", k) for _, k in tokens)),
        ("tokenizer.ggml.bos_token_id", u32, struct.pack("<I", 2)),
        ("tokenizer.ggml.eos_token_id", u32, struct.pack("<I", 1)),
        ("tokenizer.ggml.unknown_token_id", u32, struct.pack("<I", 3)),
        ("tokenizer.ggml.add_bos_token", yes, b"\1"),
        ("tokenizer.ggml.add_eos_token", yes, b"\1"),
        ("tokenizer.ggml.add_space_prefix", yes, b"\1"),
    ]
    return len(said), b"".join(text(k) + struct.pack("<I", kind) + body for k, kind, body in said)


def cut(tokens, line):
    """Joins the two neighbours whose piece stands highest, the first of equals, until none is left to join."""
    number = {p: i for i, (p, kind) in enumerate(tokens) if kind == NORMAL}
    parts = list("".join(SPACE + word for word in line.split()))
    while True:
        found = [(number[a + b], i) for i, (a, b) in enumerate(zip(parts, parts[1:])) if a + b in number]
        if not found:
            break
        i = min(found)[1]
        parts[i:i + 2] = [parts[i] + parts[i + 1]]
    spelt = {p: i for i, (p, kind) in enumerate(tokens) if kind == BYTE}
    out = []
    for p in parts:
        out += [number[p]] if p in number else [spelt[f"<0x{b:02X}>"] for b in p.encode("utf-8")]
    return [2] + out + [1]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def times(rows, x):
    return [dot(row, x) for row in rows]


def norm(x, stretch):
    mean = sum(x) / len(x)
    by = math.sqrt(sum((v - mean) ** 2 for v in x) / len(x) + EPS)
    return [(v - mean) / by * s for v, s in zip(x, stretch)]


def turned(x, place):
    size = len(x)
    angles = [place / TURN ** (2 * d / size) for d in range(size // 2)] * 2
    other = [-v for v in x[size // 2:]] + x[:size // 2]
    return [v * math.cos(a) + o * math.sin(a) for v, o, a in zip(x, other, angles)]


def look(w, xs, reach):
    part = DIMS // HEADS
    qkv = [times(w["attn_qkv"], x) for x in xs]
    out = []
    for t in range(len(xs)):
        line = []
        for h in range(HEADS):
            def of(s, which):
                at = which * DIMS + h * part
                return qkv[s][at:at + part]
            seen = [s for s in range(len(xs)) if abs(s - t) <= reach]
            q = turned(of(t, 0), t)
            share = [math.exp(dot(q, turned(of(s, 1), s)) / math.sqrt(part)) for s in seen]
            line += [sum(a * of(s, 2)[d] for a, s in zip(share, seen)) / sum(share) for d in range(part)]
        out.append(times(w["attn_output"], line))
    return out


def embed(net, ids):
    xs = [norm(net["token_embd"][i], net["token_embd_norm"]) for i in ids]
    for n, w in enumerate(net["layers"]):
        inner = [norm(x, w["attn_norm"]) if n else x for x in xs]
        seen = look(w, inner, len(ids) if n % EVERY == 0 else WINDOW // 2)
        xs = [[a + b for a, b in zip(x, s)] for x, s in zip(xs, seen)]
        for t, x in enumerate(xs):
            up = times(w["ffn_up"], norm(x, w["ffn_norm"]))
            bent = [v * 0.5 * (1 + math.erf(v / math.sqrt(2))) * gate for v, gate in zip(up[:INNER], up[INNER:])]
            xs[t] = [a + b for a, b in zip(x, times(w["ffn_down"], bent))]
    xs = [norm(x, net["output_norm"]) for x in xs]
    mean = [sum(x[d] for x in xs) for d in range(DIMS)]
    size = math.sqrt(dot(mean, mean))
    return [v / size for v in mean]


def main():
    to_net, to_rows = sys.argv[1:]
    chance = random.Random(284)
    tokens = pieces()
    infos, body, net = [], bytearray(), {"layers": [{} for _ in range(LAYERS)]}

    def put(name, rows, cols, spread):
        """rows 0: a norm, held as floats."""
        nonlocal body
        body += b"\0" * (-len(body) % 32)
        numbers = [[chance.gauss(0 if rows else 1, spread) for _ in range(cols)] for _ in range(rows or 1)]
        if rows:
            data, back = as_bytes(numbers)
            infos.append(text(name) + struct.pack("<IQQIQ", 2, cols, rows, 8, len(body)))
        else:
            data = struct.pack(f"<{cols}f", *numbers[0])
            back = list(struct.unpack(f"<{cols}f", data))
            infos.append(text(name) + struct.pack("<IQIQ", 1, cols, 0, len(body)))
        body += data
        return back

    net["token_embd"] = put("token_embd.weight", len(tokens), DIMS, 0.5)
    net["token_embd_norm"] = put("token_embd_norm.weight", 0, DIMS, 0.2)
    for n, w in enumerate(net["layers"]):
        for name, rows, cols in (("attn_norm", 0, DIMS), ("ffn_norm", 0, DIMS), ("attn_qkv", 3 * DIMS, DIMS),
                                 ("attn_output", DIMS, DIMS), ("ffn_up", 2 * INNER, DIMS), ("ffn_down", DIMS, INNER)):
            if n or name != "attn_norm":  # the first layer has none
                w[name] = put(f"blk.{n}.{name}.weight", rows, cols, 0.2)
    net["output_norm"] = put("output_norm.weight", 0, DIMS, 0.2)

    count, said = head(tokens)
    front = b"GGUF" + struct.pack("<IQQ", 3, len(infos), count) + said + b"".join(infos)
    with open(to_net, "wb") as f:
        f.write(front + b"\0" * (-len(front) % 32) + body)
    rows = []
    for line in TEXTS:
        ids = cut(tokens, line)
        numbers = [round(v, 5) for v in embed(net, ids)]
        rows.append(json.dumps({"side": "k", "text": line, "pieces": ids, "numbers": numbers}, ensure_ascii=True))
    with open(to_rows, "w", encoding="ascii", newline="\n") as f:
        f.write("[\n  " + ",\n  ".join(rows) + "\n]\n")


if __name__ == "__main__":
    main()
