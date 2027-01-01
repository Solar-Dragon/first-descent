#!/usr/bin/env python3
"""Creates a bootable FFS ADF (880 KB) from a directory: mkadf.py DIR OUT.adf LABEL"""
import pathlib
import struct
import sys

BLOCKS, ROOT, BITMAP, TABLE = 1760, 880, 881, 72
BOOT_CODE = bytes.fromhex(
    "43fa00184eaeffa04a80670a20402068001670004e7570ff60fa") + b"dos.library\0"


class Disk:
    def __init__(self, label):
        self.data = {}
        self.used = {ROOT, BITMAP}
        self.next = ROOT + 2
        root = self.header(ROOT, label, 1, 0)
        root[1] = 0
        root[3] = TABLE
        root[78] = 0xFFFFFFFF
        root[79] = BITMAP

    def alloc(self):
        while self.next in self.used:
            self.next += 1
        if self.next >= BLOCKS:
            self.next = 2
            while self.next in self.used:
                self.next += 1
        self.used.add(self.next)
        if len(self.used) > BLOCKS - 3:
            sys.exit("disk full")
        return self.next

    def header(self, key, name, secondary, parent):
        block = [0] * 128
        block[0], block[1] = 2, key
        raw = name.encode("latin-1")
        assert len(raw) <= 30
        block[108:116] = struct.unpack(">8L", (bytes([len(raw)]) + raw).ljust(32, b"\0"))
        block[125], block[127] = parent, secondary & 0xFFFFFFFF
        self.data[key] = block
        return block

    def link(self, parent, name, key):
        value = len(name)
        for char in name.upper().encode("latin-1"):
            value = (value * 13 + char) & 0x7FF
        slot = 6 + value % TABLE
        self.data[key][124] = self.data[parent][slot]
        self.data[parent][slot] = key

    def add(self, path, parent):
        key = self.alloc()
        if path.is_dir():
            self.header(key, path.name, 2, parent)
            self.link(parent, path.name, key)
            for child in sorted(path.iterdir()):
                self.add(child, key)
            return
        content = path.read_bytes()
        block = self.header(key, path.name, -3, parent)
        block[81] = len(content)
        self.link(parent, path.name, key)
        chunks = [content[i:i + 512] for i in range(0, len(content), 512)]
        for start in range(0, len(chunks), TABLE):
            if start:
                extension = self.alloc()
                block[126] = extension
                block = [0] * 128
                block[0], block[1], block[125], block[127] = 16, extension, key, 0xFFFFFFFD
                self.data[extension] = block
            part = chunks[start:start + TABLE]
            block[2] = len(part)
            for i, chunk in enumerate(part):
                sector = self.alloc()
                self.data[sector] = chunk.ljust(512, b"\0")
                block[77 - i] = sector
            if not start:
                block[4] = block[77]

    def image(self):
        bitmap = [0] * 128
        for sector in range(2, BLOCKS):
            if sector not in self.used:
                bitmap[1 + (sector - 2) // 32] |= 1 << ((sector - 2) % 32)
        bitmap[0] = -sum(bitmap) & 0xFFFFFFFF
        out = bytearray(BLOCKS * 512)
        for sector, block in {**self.data, BITMAP: bitmap}.items():
            if isinstance(block, list):
                if sector != BITMAP:
                    block[5] = -sum(block) & 0xFFFFFFFF
                block = struct.pack(">128L", *block)
            out[sector * 512:sector * 512 + 512] = block
        boot = bytearray((b"DOS\1" + bytes(4) + struct.pack(">L", ROOT) + BOOT_CODE).ljust(1024, b"\0"))
        total = 0
        for (value,) in struct.iter_unpack(">L", boot):
            total += value
            if total > 0xFFFFFFFF:
                total = (total & 0xFFFFFFFF) + 1
        boot[4:8] = struct.pack(">L", ~total & 0xFFFFFFFF)
        out[:1024] = boot
        return out


source, target, label = sys.argv[1:]
disk = Disk(label)
for entry in sorted(pathlib.Path(source).iterdir()):
    disk.add(entry, ROOT)
pathlib.Path(target).write_bytes(disk.image())
print(f"{target}: {len(disk.used)} of {BLOCKS} blocks used")
