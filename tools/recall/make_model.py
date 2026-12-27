#!/usr/bin/env python3
"""Makes EldenNet's search model (proposal 0023 §4; O284) out of a published one, with Python's own library alone.

    make_model.py WEIGHTS TOKENIZER OUT --name bge-small-en-v1.5 [--ask PREFIX] [--places 256]

WEIGHTS is the model's model.safetensors (a BERT encoder), TOKENIZER its tokenizer.json (WordPiece, uncased). Every
matrix becomes one byte a number, a row at a time: the row's largest number is 127, and the scale that brings it back
stands behind the matrix. What the net adds or stretches by (biases, norms, places) stays as it is. Only plain
arithmetic on whole numbers and doubles is used, so the same input gives the same bytes on every computer; the build
holds the result to a pinned SHA-256 (cmake/search_model.cmake).

The file's form is in src/en-recall/include/en/recall/model.hpp.
"""

import argparse
import array
import json
import struct
import sys

FORM = 1
MAGIC = b"ENRECALL"


class Weights:
    """A safetensors file's numbers, all of them 32-bit floats here."""

    def __init__(self, path):
        self.file = open(path, "rb")
        size = struct.unpack("<Q", self.file.read(8))[0]
        self.head = json.loads(self.file.read(size))
        self.base = 8 + size

    def take(self, name, shape):
        entry = self.head[name]
        if entry["dtype"] != "F32" or entry["shape"] != list(shape):
            raise SystemExit(f"{name}: {entry['dtype']} {entry['shape']}, wanted F32 {list(shape)}")
        begin, end = entry["data_offsets"]
        self.file.seek(self.base + begin)
        out = array.array("f")
        out.frombytes(self.file.read(end - begin))
        if sys.byteorder == "big":
            out.byteswap()
        return out


def floats(values):
    out = array.array("f", values)
    if sys.byteorder == "big":
        out.byteswap()
    return out.tobytes()


def bytes_of(values, rows, cols):
    """One byte a number, then a scale a row."""
    body = bytearray()
    scales = []
    for r in range(rows):
        row = values[r * cols : (r + 1) * cols]
        scale = max(max(row), -min(row)) / 127.0
        # The scale as the file holds it: the numbers are rounded by the same one that brings them back.
        scale = struct.unpack("<f", struct.pack("<f", scale))[0]
        scales.append(scale)
        if scale == 0.0:
            body += bytes(cols)
        else:
            body += array.array("b", [max(-127, min(127, round(v / scale))) for v in row]).tobytes()
    return bytes(body) + b"\0" * (-len(body) % 4) + floats(scales)


def config_of(weights):
    """What the net's own shapes say: nothing is taken from a second file."""
    words, dims = weights.head["embeddings.word_embeddings.weight"]["shape"]
    places = weights.head["embeddings.position_embeddings.weight"]["shape"][0]
    inner = weights.head["encoder.layer.0.intermediate.dense.weight"]["shape"][0]
    layers = 0
    while f"encoder.layer.{layers}.output.dense.weight" in weights.head:
        layers += 1
    return words, dims, places, inner, layers


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("weights")
    ap.add_argument("tokenizer")
    ap.add_argument("out")
    ap.add_argument("--name", required=True)
    ap.add_argument("--ask", default="", help="what stands before a line that is searched with")
    ap.add_argument("--least", type=float, required=True, help="from here on a text may be what a line is about")
    ap.add_argument("--twin", type=float, required=True, help="from here on two texts tell the same thing")
    ap.add_argument("--everyday", type=float, help="a line's own bound is its likeness to the three nearest of "
                    "src/en-recall/src/everyday.hpp, less this (never below --least); left out: one bound for every line")
    ap.add_argument("--places", type=int, default=256, help="the longest text, in pieces")
    ap.add_argument("--heads", type=int, default=12)
    args = ap.parse_args()

    w = Weights(args.weights)
    words, dims, places, inner, layers = config_of(w)
    places = min(places, args.places)
    with open(args.tokenizer, encoding="utf-8") as f:
        cut = json.load(f)["model"]
    if cut["type"] != "WordPiece" or cut["continuing_subword_prefix"] != "##":
        raise SystemExit("the tokenizer isn't WordPiece as BERT has it")
    pieces = [None] * words
    for piece, number in cut["vocab"].items():
        pieces[number] = piece
    if None in pieces or any("\n" in p for p in pieces):
        raise SystemExit("the tokenizer's pieces don't fit the net's")

    body = bytearray()
    tensors = {}

    def put(name, data):
        body.extend(b"\0" * (-len(body) % 64))
        tensors[name] = len(body)
        body.extend(data)

    def matrix(name, source, rows, cols):
        put(name, bytes_of(w.take(source, (rows, cols)), rows, cols))

    def plain(name, source, count):
        put(name, floats(w.take(source, (count,))))

    matrix("words", "embeddings.word_embeddings.weight", words, dims)
    where = w.take("embeddings.position_embeddings.weight",
                   w.head["embeddings.position_embeddings.weight"]["shape"])
    # Every text is one sentence of the first kind, so that kind's numbers join the places'.
    kind = w.take("embeddings.token_type_embeddings.weight", (2, dims))[:dims]
    put("places", floats([where[p * dims + d] + kind[d] for p in range(places) for d in range(dims)]))
    plain("norm", "embeddings.LayerNorm.weight", dims)
    plain("norm+", "embeddings.LayerNorm.bias", dims)
    for n in range(layers):
        at = f"encoder.layer.{n}."
        for short, long, rows, cols in (
            ("q", "attention.self.query", dims, dims),
            ("k", "attention.self.key", dims, dims),
            ("v", "attention.self.value", dims, dims),
            ("o", "attention.output.dense", dims, dims),
            ("up", "intermediate.dense", inner, dims),
            ("down", "output.dense", dims, inner),
        ):
            matrix(f"{n}.{short}", f"{at}{long}.weight", rows, cols)
            plain(f"{n}.{short}+", f"{at}{long}.bias", rows)
        for short, long in (("norm1", "attention.output.LayerNorm"), ("norm2", "output.LayerNorm")):
            plain(f"{n}.{short}", f"{at}{long}.weight", dims)
            plain(f"{n}.{short}+", f"{at}{long}.bias", dims)
    text = "\n".join(pieces).encode("utf-8")
    put("pieces", text)

    head = {
        "name": args.name, "net": "bert", "cut": "wordpiece", "ask": args.ask,
        "words": words, "dims": dims, "places": places, "inner": inner, "layers": layers, "heads": args.heads,
        "pieces": len(text), "least": args.least, "twin": args.twin, "at": tensors,
    }
    if args.everyday is not None:
        head["everyday"] = args.everyday
    told = json.dumps(head, separators=(",", ":"), sort_keys=True, ensure_ascii=True).encode("ascii")
    told += b" " * (-(16 + len(told)) % 64)
    with open(args.out, "wb") as f:
        f.write(MAGIC + struct.pack("<II", FORM, len(told)) + told + body)


if __name__ == "__main__":
    main()
