#!/usr/bin/env python3
# Small valid starting images for each mode.
import gzip
import io
import random
import struct
import zipfile

ZERO140 = bytes(140 * 1024)


def w(name, data):
    open(name + '.seed', 'wb').write(data)


def pat(n):
    return bytes((i * 7 + (i >> 8)) & 0xff for i in range(n))


w('dsk', pat(140 * 1024))
w('nib', (b'\xff' * 16 + b'\xd5\xaa\x96' + b'\xaa' * 8 + b'\xde\xaa\xeb' +
          b'\xd5\xaa\xad' + b'\x96' * 343 + b'\xde\xaa\xeb') * 35 * 16)
w('po', pat(800 * 1024))


def img2(fmt, data):
    h = b'2IMGKEGS' + struct.pack('<HHIIIII', 64, 1, fmt, 0, len(data) // 512,
                                  64, len(data))
    return h.ljust(64, b'\0') + data


w('2mg', img2(1, pat(140 * 1024)))
w('2mg-dos', img2(0, pat(140 * 1024)))

h = bytearray(0x54)
h[0] = 4
h[1:5] = b'DISK'
h[0x40:0x44] = struct.pack('>I', 800 * 1024)
h[0x52] = 1
w('dc', bytes(h) + pat(800 * 1024))

w('gz', gzip.compress(ZERO140))
# Incompressible data gives stored blocks, text gives Huffman blocks
random.seed(1)
w('gz-stored', gzip.compress(bytes(random.getrandbits(8)
                                   for _ in range(140 * 1024))))
w('gz-huff', gzip.compress((b'the quick brown fox %d\n' * 8000)[:140 * 1024]))

z = io.BytesIO()
with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as f:
    f.writestr('a.po', pat(3000))
    f.writestr('dir/b.2mg', img2(1, bytes(1024)))
w('zip', z.getvalue())
z = io.BytesIO()
with zipfile.ZipFile(z, 'w') as f:
    f.writestr('a.po', pat(2048))
w('zip-stored', z.getvalue())


def nufx(fmt, data):
    master = bytearray(48)
    master[0:6] = b'N\xf5F\xe9l\xe5'
    struct.pack_into('<I', master, 8, 1)
    rec = bytearray(58)
    rec[0:4] = b'N\xf5F\xd8'
    struct.pack_into('<HHI', rec, 6, 58, 1, 1)
    struct.pack_into('<IH', rec, 26, 280, 512)
    thread = struct.pack('<HHHHII', 2, fmt, 1, 0, 143360, len(data))
    return bytes(master + rec) + thread + data


# Format 0 is stored; 2 and 3 are LZW/1 and LZW/2 with 4K chunks left raw
w('sdk', nufx(0, ZERO140))
w('sdk-lzw1', nufx(2, b'\0\0\xfe\x00' + (b'\x00\x10\x00' + bytes(4096)) * 35))
w('sdk-lzw2', nufx(3, b'\x00\xfe' + (b'\x00\x10' + bytes(4096)) * 35))


def pm(start, count, name):
    b = bytearray(512)
    struct.pack_into('>HHIII', b, 0, 0x504d, 0, 2, start, count)
    b[16:16 + len(name)] = name
    b[48:48 + 9] = b'Apple_PRO'
    struct.pack_into('>II', b, 80, 0, count)
    return bytes(b)


drv = bytearray(512)
struct.pack_into('>HHI', drv, 0, 0x4552, 512, 64)
w('part', bytes(drv) + pm(8, 16, b'one') + pm(24, 16, b'two') + pat(61 * 512))


def applesingle(entries):
    out = struct.pack('>II16xH', 0x00051600, 0x00020000, len(entries))
    off = len(out) + 12 * len(entries)
    for eid, data in entries:
        out += struct.pack('>III', eid, off, len(data))
        off += len(data)
    return out + b''.join(d for _, d in entries)


w('as', applesingle([(1, pat(1500)), (2, pat(700)), (9, bytes(32))]))
w('as-v1', applesingle([(1, pat(100)), (7, b'ProDOS' + bytes(10))]))


def smartport(cmd, unit, block=2, code=0, count=3):
    ext = cmd & 0x40
    plist = bytes([count, unit]) + struct.pack('<I' if ext else '<H', 0x2000)
    if cmd & 0x3f in (0, 4):
        plist += bytes([code])
    else:
        plist += struct.pack('<I', block)[:4 if ext else 3]
    return bytes([0, cmd]) + plist.ljust(14, b'\0')


def prodos(cmd, unit, block=2):
    return (bytes([1, 0, cmd, unit]) + struct.pack('<HH', 0x2000, block)
            ).ljust(16, b'\0')


w('smpt', b''.join(
    [smartport(c, u, code=s) for c in (0, 0x40) for u in (0, 1, 2)
     for s in (0, 3)] +
    [smartport(c, u) for c in (1, 2, 0x41, 0x42) for u in (1, 2)] +
    [smartport(3, 1, count=1), smartport(4, 1, code=0)]))
w('smpt-prodos', b''.join(prodos(c, u) for c in (0, 1, 2, 3)
                          for u in (0x70, 0xf0)))
w('cfg', b'''# comment
s5d1 =
s5d2 = #none.po
s6d1 = none.dsk
s7d1 = none.hdv
s7d2 = :part name:none.hdv
s7d3 = ;2:none.hdv
s7d11 = @800:folder
g_limit_speed = 2
g_cfg_rom_path = ROM.03
rom = ROM.01
lastdir = /tmp
bram1[00] = 00 00 00 01 00 00 0d 06 02 01 01 00 01 00 00 00
bram3[f0] = ff ff ff ff ff ff ff ff ff ff ff ff 5d 09 f7 a3
''')
w('imap', b'''# comment
key:A = adb:0x00
ctrl+shift+key:F12 = action:reset
key:0x29 = none
mouse:RIGHT = butn:1
wheel:UP = adb:0x3e
pad:south = butn:0
axis:leftx = pdl:0 invert
axis:left_trigger = mouse:1
''')
open('smpt.2mg.gz', 'wb').write(gzip.compress(img2(1, pat(16 * 512))))
