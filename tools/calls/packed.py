"""EldenNet's logs wherever they stand: its `logs` folder, a copy of it, one file, or the `.7z` that System › Logs'
Pack all logs makes (O258), or F7 at a test list's end, read without unpacking it to the disk.

The archive is read as src/en-logs/src/archive.cpp writes it: one LZMA stream with the logs, one with the pictures as
they are, either or both, and a plain header behind them, by 7-Zip's own description of the format. Any other `.7z` is
refused with a word, never guessed at.
"""
import lzma
import pathlib
import struct
import zlib

SIGNATURE = b"7z\xbc\xaf\x27\x1c\x00\x04"
MOST = 1 << 30  # bytes unpacked: past it no archive of logs is meant
STRANGE = "not packed by EldenNet: unpack it and give the folder"


def read_7z(whole):
    """What the archive holds, by name. ValueError when it is not whole, or not one of EldenNet's own."""
    try:
        return _read(whole)
    except (IndexError, struct.error, UnicodeDecodeError, lzma.LZMAError) as e:
        raise ValueError("the archive can't be read: %s" % e) from e


def _read(whole):
    if whole[:8] != SIGNATURE or zlib.crc32(whole[12:32]) != struct.unpack("<I", whole[8:12])[0]:
        raise ValueError("no .7z, or a first header that isn't right")
    at, size, crc = struct.unpack("<QQI", whole[12:32])
    head = whole[32 + at:]
    if len(head) != size or zlib.crc32(head) != crc:
        raise ValueError("the archive is not whole")
    place = 0

    def take(n):
        nonlocal place
        if n < 0 or place + n > len(head):
            raise ValueError("the archive's header ends early")
        place += n
        return head[place - n:place]

    def number():
        first = take(1)[0]
        value, mask = 0, 0x80
        for i in range(8):
            if not first & mask:
                return value + ((first & (mask - 1)) << (8 * i))
            value += take(1)[0] << (8 * i)
            mask >>= 1
        return value

    def expect(*ids):
        if tuple(take(len(ids))) != ids:
            raise ValueError(STRANGE)

    expect(1, 4, 6, 0)
    parts = number()
    if parts not in (1, 2):
        raise ValueError(STRANGE)
    expect(9)
    packed = [number() for _ in range(parts)]
    expect(0, 7, 11, parts, 0)
    coders = []  # of each part: how its LZMA is to be read, or None where it lies as it is
    for _ in range(parts):
        expect(1)
        if (named := take(1)[0]) == 0x23:
            expect(3, 1, 1, 5)
            properties, room = take(1)[0], struct.unpack("<I", take(4))[0]
            coders.append({"id": lzma.FILTER_LZMA1, "dict_size": room, "lc": properties % 9, "lp": properties // 9 % 5,
                           "pb": properties // 45})
        elif named == 1:
            expect(0)
            coders.append(None)
        else:
            raise ValueError(STRANGE)
    expect(12)
    unpacked = [number() for _ in range(parts)]
    if sum(unpacked) > MOST:
        raise ValueError("the archive says it holds %d bytes" % sum(unpacked))
    expect(0, 8, 13)
    held = [number() for _ in range(parts)]  # how many files lie in each part
    streams = sum(held)
    if streams > len(head):
        raise ValueError("the archive's header ends early")
    if streams > parts:
        expect(9)
    sizes = []
    for n, whole_part in zip(held, unpacked):  # the last one's of each is the rest
        of = [number() for _ in range(n - 1)]
        sizes += of + [whole_part - sum(of)]
    expect(10, 1)
    crcs = struct.unpack("<%dI" % streams, take(4 * streams))
    expect(0, 0, 5)
    count = number()
    names, empty = [], [False] * count
    while (kind := take(1)[0]) != 0:
        body = take(number())
        if kind == 17:
            names = body[1:].decode("utf-16-le").split("\0")[:-1]
        elif kind == 14:
            empty = [bool(body[i // 8] & 0x80 >> i % 8) for i in range(count)]
    if len(names) != count or empty.count(False) != streams:
        raise ValueError("%d names and %d streams for %d files" % (len(names), streams, count))
    body, start = b"", 32
    for coder, size, most in zip(coders, packed, unpacked):
        part = whole[start:start + size]
        if coder is not None:
            part = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[coder]).decompress(part, most)
        if len(part) != most:
            raise ValueError("a part of the archive is not whole")
        body += part
        start += size
    out, from_ = {}, 0
    left = list(zip(sizes, crcs))
    for name, none in zip(names, empty):
        size, crc = (0, 0) if none else left.pop(0)
        out[name] = body[from_:from_ + size]
        if len(out[name]) != size or zlib.crc32(out[name]) != crc:
            raise ValueError("%s is not whole" % name)
        from_ += size
    return out


class Logs:
    """The logs at a path. `read(name)` gives a file's text by its name in the folder, None when it is not there."""

    def __init__(self, path):
        self.path = pathlib.Path(path)
        self.held = None
        if not self.path.is_dir():
            with open(self.path, "rb") as f:
                start = f.read(len(SIGNATURE))
                if start[:6] == SIGNATURE[:6]:
                    self.held = read_7z(start + f.read())

    @property
    def single(self):
        """One log given by itself, not a folder or an archive of them."""
        return self.held is None and not self.path.is_dir()

    def names(self):
        if self.held is not None:
            return sorted(self.held)
        if self.single:
            return [self.path.name]
        return sorted(p.relative_to(self.path).as_posix() for p in self.path.rglob("*") if p.is_file())

    def read(self, name):
        if self.held is not None:
            data = self.held.get(name)
        else:
            f = self.path if self.single else self.path / name
            data = f.read_bytes() if f.is_file() else None
        return None if data is None else data.decode("utf-8", errors="replace")
