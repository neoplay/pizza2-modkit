#!/usr/bin/env python3
"""Lists or extracts the game's resource archives.

  pak.py list FILE.pak
  pak.py extract FILE.pak OUTPUT_DIR [REGEX]
"""
import os
import re
import struct
import sys

MAGIC = b"ResourceFile-ID-7654\n\r"
HEADER_SIZE = 0x6C


class Pak:
    def __init__(self, path):
        self.file = open(path, "rb")
        header = self.file.read(HEADER_SIZE)
        if not header.startswith(MAGIC):
            raise SystemExit("not a Pizza Connection 2 archive")
        size, _version, obfuscated = struct.unpack_from("<III", header, 0x60)
        directory = self.file.read(size)
        if obfuscated:
            directory = bytes(((b - i) & 255) ^ 0xAA for i, b in enumerate(directory))
        count = struct.unpack_from("<I", directory)[0]
        names = 4 + count * 20
        self.entries = []  # (name, size, offset)
        for i in range(count):
            _time, size, offset, name = struct.unpack_from("<QIII", directory, 4 + i * 20)
            end = directory.index(b"\0", names + name)
            self.entries.append((directory[names + name : end].decode("cp1252"), size, offset))

    def read(self, entry):
        self.file.seek(HEADER_SIZE + entry[2])
        return self.file.read(entry[1])


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("list", "extract"):
        raise SystemExit(__doc__)
    pak = Pak(sys.argv[2])
    if sys.argv[1] == "list":
        for name, size, _offset in pak.entries:
            print(f"{size:10d}  {name}")
        return
    output = os.path.realpath(sys.argv[3])
    pattern = re.compile(sys.argv[4] if len(sys.argv) > 4 else "", re.IGNORECASE)
    for entry in filter(lambda e: pattern.search(e[0]), pak.entries):
        target = os.path.realpath(os.path.join(output, *entry[0].split("\\")))
        if not target.startswith(output + os.sep):
            raise SystemExit(f"unsafe path in archive: {entry[0]}")
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, "wb") as file:
            file.write(pak.read(entry))


if __name__ == "__main__":
    main()
