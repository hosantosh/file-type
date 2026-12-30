# PS5 File Type. GPLv3 or later.
"""Makes small sample files, one per format, each with the text the detector has to answer. Usage: make_samples.py <folder>"""
import gzip, io, lzma, bz2, os, struct, sys, tarfile, zipfile, random, zlib
d = sys.argv[1]; os.makedirs(d, exist_ok=True); want = []
def w(name, data, kind, fits=1, warn=""):
    open(os.path.join(d, name), "wb").write(data); want.append((name, kind, fits, warn))
def z(files):
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w", zipfile.ZIP_DEFLATED) as f:
        for n, c in files: f.writestr(n, c)
    return b.getvalue()
def tar(files):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w") as f:
        for n, c in files:
            i = tarfile.TarInfo(n); i.size = len(c); f.addfile(i, io.BytesIO(c))
    return b.getvalue()
def pfs(bs, blocks, body=b"", mode=8):
    h = bytearray(bs * blocks); struct.pack_into("<qq", h, 0, 2, 20130315); struct.pack_into("<H", h, 0x1c, mode)
    struct.pack_into("<I", h, 0x20, bs); struct.pack_into("<q", h, 0x38, blocks); h[bs * 3:bs * 3 + len(body)] = body; return bytes(h)
def self_(magic, et, ptype=1):
    h = bytearray(0x400); h[:4] = magic; struct.pack_into("<H", h, 0x18, 2); e = 0x60
    h[e:e+4] = b"\x7fELF"; struct.pack_into("<H", h, e+16, et); struct.pack_into("<HH", h, e+54, 0x38, 1)
    x = (e + 64 + 0x38 + 15) & ~15; struct.pack_into("<QQ", h, x, 0x3100000000000002, ptype); return bytes(h)
def exfat(shift, size=None):
    h = bytearray(4 << 20); h[:11] = b"\xeb\x76\x90EXFAT   "; struct.pack_into("<Q", h, 0x48, (size or len(h)) // 512); h[0x6c] = 9; h[0x6d] = shift; h[510:512] = b"\x55\xaa"; return bytes(h)
def ufs(over=0):
    h = bytearray(2 << 20); s = 65536; struct.pack_into("<ii", h, s+48, 32768, 4096); struct.pack_into("<q", h, s+1080, len(h)//4096 + over); struct.pack_into("<I", h, s+1372, 0x19540119); return bytes(h)
def pkg(m, off, field):
    h = bytearray(off + 0x100); h[:4] = m
    if field: struct.pack_into("<Q", h, field, off)
    h[off:off+4] = b"\x7fCNT"; h[off+0x40:off+0x64] = b"UP0000-PPSA00001_00-SAMPLE0000000000"; return bytes(h)
rnd = random.Random(1).randbytes(20000)
w("game.exfat", exfat(7), "exFAT game image"); w("small_cluster.exfat", exfat(3), "exFAT game image", 1, "not 64 KB"); w("cut.exfat", exfat(7, 9 << 20), "exFAT game image", 1, "cut short")
w("game.ffpkg", ufs(), "UFS2 game image"); w("cut.ffpkg", ufs(999), "UFS2 game image", 1, "cut short"); w("ufs_named.exfat", ufs(), "UFS2 game image", 0)
w("game.ffpfs", pfs(65536, 6), "PFS game image"); w("game.ffpfsc", pfs(65536, 6, b"PFSC" + b"\0"*40), "Compressed game image"); w("really_c.ffpfs", pfs(65536, 6, b"PFSC"), "Compressed game image", 0)
w("a.zip", z([("game/readme.txt", b"x")]), "ZIP"); w("dump.zip", z([("PPSA1/eboot.bin", b"x"), ("PPSA1/sce_sys/param.json", b"{}")]), "ZIP"); w("cut.zip", z([("a", rnd)])[:9000], "ZIP", 1, "end record")
w("b.jar", z([("META-INF/MANIFEST.MF", b"Manifest-Version: 1.0\n"), ("A.class", b"x")]), "Java archive"); w("jar_as.zip", z([("META-INF/MANIFEST.MF", b"x")]), "Java archive", 0); w("renamed.pkg", z([("x.ffpkg", b"x")]), "ZIP", 0)
w("a.rar", b"Rar!\x1a\x07\x01\x00" + rnd[:99], "RAR archive (version 5"); w("old.rar", b"Rar!\x1a\x07\x00" + rnd[:99], "RAR archive (version 4")
w("a.7z", b"7z\xbc\xaf\x27\x1c\0\4" + b"\0"*4 + struct.pack("<QQ", 100, 20) + b"\0"*4 + rnd[:120], "7-Zip"); w("cut.7z", b"7z\xbc\xaf\x27\x1c\0\4" + b"\0"*4 + struct.pack("<QQ", 90000, 20) + b"\0"*4 + rnd[:120], "7-Zip", 1, "cut short")
T = tar([("PPSA1/eboot.bin", rnd), ("b.txt", b"hello " * 900)])
for lv in (0, 1, 9): w(f"l{lv}.tar.gz", gzip.compress(T, lv), "tar.gz")
co = zlib.compressobj(9, zlib.DEFLATED, 31, 9, zlib.Z_FIXED); w("fixed.tar.gz", co.compress(T) + co.flush(), "tar.gz")
b = io.BytesIO(); g = gzip.GzipFile("inside.txt", "wb", 9, b); g.write(b"abc " * 2000); g.close(); w("plain.gz", b.getvalue(), "gzip"); w("fake.tar.gz", b.getvalue(), "gzip", 0); w("bad.gz", b"\x1f\x8b\x08\0\0\0\0\0\0\0" + b"\xff"*200, "gzip", 1, "damaged")
w("t.tar", T, "tar archive"); w("a.zst", b"\x28\xb5\x2f\xfd" + rnd[:99], "Zstandard"); w("a.tar.zst", b"\x28\xb5\x2f\xfd" + rnd[:99], "Zstandard archive"); w("a.xz", lzma.compress(b"x"), "XZ"); w("a.bz2", bz2.compress(b"xyz"), "bzip2")
w("ps5.pkg", pkg(b"\x7fFIH", 0x1000, 0x58), "PS5 package"); w("ps5.fpkg", pkg(b"\x7fFIH", 0x1000, 0x58), "PS5 package"); w("cut.pkg", pkg(b"\x7fFIH", 0x1000, 0x58)[:0x800], "PS5 package", 1, "cut short"); w("ps4.pkg", pkg(b"\x7fCNT", 0, 0), "PS4 package")
w("PS5UPDATE.PUP", b"SLB2" + b"\0"*600, "System software update", 1, "Do NOT install")
for m, n in ((b"\x54\x14\xf5\xee", "5"), (b"\x4f\x15\x3d\x1d", "4")):
    os.makedirs(os.path.join(d, "s" + n), exist_ok=True); w(f"s{n}/eboot.bin", self_(m, 0xfe10), "Signed program"); w(f"s{n}/lib.prx", self_(m, 0xfe18), "Signed library"); w(f"s{n}/lib.sprx", self_(m, 0xfe18, 9), "Signed library")
w("lib_as.elf", self_(b"\x54\x14\xf5\xee", 0xfe18), "Signed library", 0)
w("p.gp5", b'<?xml version="1.0"?>\r\n<psproject fmt="gp5" version="1000"></psproject>', "PS5 package project"); w("p.gp4", b'<?xml version="1.0"?>\n<psproject fmt="gp4"></psproject>', "PS4 package project")
w("param.json", b'\xef\xbb\xbf{ "titleId": "PPSA00001", "contentId": "UP0000", "requiredSystemSoftwareVersion": "0x1500000000000000"}', "PS5 app description"); w("other.json", b'{"a": 1}', "JSON")
w("a.js", b"async function main() {\n const x = 1; return y => { x === y } }", "JavaScript"); w("a.lua", b"local x = 1\r\nif x ~= 2 then\r\n print(x)\r\nend\r\nlocal function f() end\r\n", "Lua script"); w("short.js", b"alert(1)", "JavaScript, going by the name", -1); w("c.lua", b"\x1bLua\x53\0", "Compiled Lua")
w("a.png", b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR" + struct.pack(">II", 512, 512) + b"\0"*20, "PNG"); w("a.dds", b"DDS " + b"\0"*200, "DDS"); w("png_as.dds", b"\x89PNG\r\n\x1a\n" + b"\0"*40, "PNG", 0)
at9 = bytes.fromhex("d242e147ba368d4d88fc61654f8c836c"); f = struct.pack("<HHIIHH", 0xfffe, 2, 48000, 1, 1, 0) + struct.pack("<HHI", 34, 4, 3) + at9 + b"\0"*12
w("a.at9", b"RIFF\0\0\0\0WAVEfmt " + struct.pack("<I", len(f)) + f + b"data\0\0\0\0", "ATRAC9"); w("wav_as.at9", b"RIFF\0\0\0\0WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 2, 48000, 1, 1, 16) + b"\0"*40, "WAV", 0)
w("x.ucp", rnd[:900], "Trophy / activity data (UCP), going by the name", -1); w("raw.bin", rnd, "Unknown", -1); w("empty.pkg", b"", "Empty", -1, "holds nothing"); w("zeros.ffpkg", b"\0" * 200000, "Starts with zeros", -1, "not complete")
w("page.zip", b"<!DOCTYPE html><html><body>404</body></html>", "Web page", 0, "failed download"); w("LICENSE.txt", b"You may, if local law allows, then end this\nlicense. The function of new terms is to require notice.\n" * 9, "Plain text")
w("t.tsv", b"a\tb\n", "Plain text", -1); w("t.pkg", b"not found", "Plain text", 0)
open(os.path.join(d, "want.tsv"), "w").write("\n".join("\t".join(map(str, x)) for x in want))
