#!/usr/bin/env python3
"""A tiny Xbox 360 executable of our own (no game data), to test the code generator on a computer without a game:

    python tools/tests/tiny_xex.py REXGLUE [WORK FOLDER]

Three functions (an entry that calls one with a loop and stores its result, and a leaf), as an unpacked XEX2. The test
passes when rexglue ends with 0 and has written all three as C++, with the loop's own statements in them.
"""
import glob
import os
import struct
import subprocess
import sys
import tempfile

BASE, TEXT = 0x82000000, 0x10000
CODE = {
    0x000: [0x7C0802A6, 0x90010008 - 0x10, 0x9421FFA0, 0x38600005, 0x48000031, 0x3D608202, 0x906B0000, 0x38210060, 0x8001FFF8, 0x7C0803A6, 0x4E800020],
    #      mflr r0     stw r0,-8(r1)      stwu r1,-96  li r3,5     bl +0x30    lis r11,0x8202  stw r3,0(r11)  addi r1,r1,96  lwz r0,-8  mtlr r0  blr
    0x040: [0x38800000, 0x7C841A14, 0x3463FFFF, 0x4082FFF8, 0x7C832378, 0x4E800020],
    #      li r4,0     add r4,r4,r3  addic. r3,r3,-1  bne -8  mr r3,r4  blr
    0x060: [0x38630001, 0x4E800020],  # addi r3,r3,1 / blr
}


def image():
    data = bytearray(0x30000)
    pdata = b''
    for offset, words in CODE.items():
        struct.pack_into('>%dI' % len(words), data, TEXT + offset, *words)
        pdata += struct.pack('>II', BASE + TEXT + offset, len(words) << 8 | 0x40000000)
    data[0x1000:0x1000 + len(pdata)] = pdata
    data[0:4] = b'MZ\x90\0'
    struct.pack_into('<I', data, 0x3C, 0x80)
    sections = [(b'.rdata', 0x1000, 0x1000, 0x40000040), (b'.text', TEXT, 0x1000, 0x60000020), (b'.data', 0x20000, 0x1000, 0xC0000040)]
    directories = [(0, 0)] * 16
    directories[3] = (0x1000, len(pdata))
    pe = b'PE\0\0' + struct.pack('<HHIIIHH', 0x1F2, len(sections), 0x12345678, 0, 0, 224, 0x0102)
    pe += struct.pack('<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII', 0x10B, 8, 0, 0x1000, 0x2000, 0, TEXT, TEXT, 0x20000, BASE, 0x1000, 0x200, 4, 0, 0, 0, 4, 0, 0, len(data), 0x400, 0,
                      14, 0, 0x40000, 0x1000, 0x100000, 0x1000, 0, 16)
    pe += b''.join(struct.pack('<II', *d) for d in directories)
    for name, address, size, flags in sections:
        pe += name.ljust(8, b'\0') + struct.pack('<IIIIIIHHI', size, address, size, address, 0, 0, 0, 0, flags)
    data[0x80:0x80 + len(pe)] = pe
    return bytes(data)


def xex():
    body = image()
    pages = len(body) >> 16
    security = struct.pack('>II', 0x184 + pages * 24, len(body)) + bytes(0x100) + struct.pack('>III', 0x174, 0, BASE) + bytes(0x14) + struct.pack('>I', 0) + \
        bytes(0x14 + 0x10 + 0x10) + struct.pack('>I', 0) + bytes(0x14) + struct.pack('>III', 0xFFFFFFFF, 0xFFFFFFFF, pages)
    security += b''.join(struct.pack('>I', 1 << 4 | kind) + bytes(0x14) for kind in (3, 1, 2))
    info = struct.pack('>IHH', 8, 0, 0)
    execution = struct.pack('>IIIIBBBBI', 0, 0x00000100, 0x00000100, 0x58585858, 0, 0, 1, 1, 0)
    at = 0x18 + 5 * 8
    options = [(0x000003FF, at), (0x00010100, BASE + TEXT), (0x00010201, BASE), (0x00020200, 0x40000), (0x00040006, at + len(info))]
    secure = (at + len(info) + len(execution) + 15) & ~15
    size = (secure + len(security) + 0xFFF) & ~0xFFF
    head = b'XEX2' + struct.pack('>IIIII', 1, size, 0, secure, len(options)) + b''.join(struct.pack('>II', *o) for o in options) + info + execution
    return (head.ljust(secure, b'\0') + security).ljust(size, b'\0') + body


def main():
    rexglue = os.path.abspath(sys.argv[1])
    work = sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()
    os.makedirs(os.path.join(work, 'assets'), exist_ok=True)
    open(os.path.join(work, 'assets', 'default.xex'), 'wb').write(xex())
    open(os.path.join(work, 'tiny_manifest.toml'), 'w').write(
        '[project]\nsdk_version = "0.10.0"\nname = "tiny"\n\n[entrypoint]\nfile_path = "assets/default.xex"\nout_directory_path = "generated"\n')
    run = subprocess.run([rexglue, 'codegen', 'tiny_manifest.toml', '--ignore-stamp'], cwd=work, capture_output=True, text=True, errors='replace',
                         env=dict(os.environ, REXGLUE_DUMP_IMAGE=os.path.join(work, 'image.bin')))
    text = ''.join(open(f, encoding='utf-8').read() for f in glob.glob(os.path.join(work, 'generated', 'tiny_recomp.*.cpp')))
    wrong = [f'sub_{BASE + TEXT + o:08X}' for o in list(CODE)[1:] if f'sub_{BASE + TEXT + o:08X}' not in text]
    if run.returncode or wrong or 'r4.u64' not in text or open(os.path.join(work, 'image.bin'), 'rb').read() != image():
        print(run.stdout[-4000:], run.stderr[-4000:])
        sys.exit(f'tiny_xex: rexglue ended with {run.returncode}; missing: {wrong}; {len(text)} characters of C++')
    print(f'tiny_xex: ok, {len(text)} characters of C++')


if __name__ == '__main__':
    main()
