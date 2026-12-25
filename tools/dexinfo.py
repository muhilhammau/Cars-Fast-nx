#!/usr/bin/env python3
"""dexinfo.py -- list native and static methods (with JNI signatures) of classes in a DEX/APK.
usage: python dexinfo.py <file.apk|classes.dex> [class-substring ...]
Example: python dexinfo.py game\\Cars.apk GL2JNILib SUtils Device DataSharing OLSLib
Without a filter it prints every class under com/gameloft that has a native method."""
import struct, sys, zipfile

def uleb(b, p):
    r = s = 0
    while True:
        x = b[p]; p += 1
        r |= (x & 0x7f) << s; s += 7
        if not x & 0x80: return r, p

def parse(b):
    u4 = lambda o: struct.unpack_from('<I', b, o)[0]
    u2 = lambda o: struct.unpack_from('<H', b, o)[0]
    ssz, soff, tsz, toff, psz, poff = u4(0x38), u4(0x3c), u4(0x40), u4(0x44), u4(0x48), u4(0x4c)
    msz, moff, csz, coff = u4(0x58), u4(0x5c), u4(0x60), u4(0x64)
    strs = []
    for i in range(ssz):
        o = u4(soff + 4 * i)
        _, o = uleb(b, o)
        e = b.index(b'\0', o)
        strs.append(b[o:e].decode('utf-8', 'replace'))
    types = [strs[u4(toff + 4 * i)] for i in range(tsz)]
    def proto(i):
        _, ret, po = struct.unpack_from('<III', b, poff + 12 * i)
        args = []
        if po:
            n = u4(po)
            args = [types[u2(po + 4 + 2 * k)] for k in range(n)]
        return '(' + ''.join(args) + ')' + types[ret]
    def method(i):
        c, p, n = struct.unpack_from('<HHI', b, moff + 8 * i)
        return types[c], strs[n], proto(p)
    out = []
    for ci in range(csz):
        cidx, _, _, _, _, _, cdata, _ = struct.unpack_from('<8I', b, coff + 32 * ci)
        if not cdata: continue
        p = cdata
        sf, inf, dm, vm = [0] * 4
        sf, p = uleb(b, p); inf, p = uleb(b, p); dm, p = uleb(b, p); vm, p = uleb(b, p)
        for _ in range(sf + inf):
            _, p = uleb(b, p); _, p = uleb(b, p)
        for count in (dm, vm):
            idx = 0
            for _ in range(count):
                d, p = uleb(b, p); fl, p = uleb(b, p); _, p = uleb(b, p)
                idx += d
                cls, name, sig = method(idx)
                out.append((cls, name, sig, fl))
    return out

def main():
    if len(sys.argv) < 2: print(__doc__); return
    path, flt = sys.argv[1], [a.lower() for a in sys.argv[2:]]
    blobs = []
    if path.lower().endswith('.dex'):
        blobs.append(open(path, 'rb').read())
    else:
        z = zipfile.ZipFile(path)
        for n in sorted(z.namelist()):
            if n.endswith('.dex'): blobs.append(z.read(n))
    rows = []
    for b in blobs: rows += parse(b)
    by = {}
    for cls, name, sig, fl in rows:
        native, static = bool(fl & 0x100), bool(fl & 0x8)
        if not (native or static): continue
        by.setdefault(cls, []).append(('native' if native else 'static', name, sig))
    for cls in sorted(by):
        c = cls[1:-1] if cls.startswith('L') else cls
        if flt:
            if not any(f in c.lower() for f in flt): continue
        elif not (c.startswith('com/gameloft') and any(k == 'native' for k, _, _ in by[cls])): continue
        print(c)
        for k, n, s in sorted(by[cls]): print('   %-6s %s %s' % (k, n, s))

main()
