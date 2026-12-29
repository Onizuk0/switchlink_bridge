"""Small, unsigned RPM v4 writer for the regular files in the Linux install tree."""
import gzip
import hashlib
import struct
import time
from pathlib import Path


def header(region, fields):
    data = bytearray()
    index = bytearray()
    count = len(fields) + 1
    for tag, (kind, values) in sorted(fields.items()):
        if not isinstance(values, list):
            values = [values]
        n = len(values)
        if kind in (3, 4):
            width, fmt = (2, 'H') if kind == 3 else (4, 'I')
            data.extend(bytes(-len(data) % width))
            raw = struct.pack(f'>{n}{fmt}', *values)
        elif kind == 7:
            raw = values[0]
            n = len(raw)
        else:
            raw = b''.join(v.encode() + b'\0' for v in values)
        index.extend(struct.pack('>4I', tag, kind, len(data), n))
        data.extend(raw)
    head = struct.pack('>8I', 0x8eade801, 0, count, len(data)+16, region, 7, len(data), 16)
    return head + index + data + struct.pack('>IIiI', region, 7, -16*count, 16)


def build(root: Path, output: Path, name: str, version: str, summary: str):
    now = int(time.time())
    paths = sorted(p for p in root.rglob('*') if p.is_file())
    names = ['/' + str(p.relative_to(root)) for p in paths]
    dirs = sorted({n[:n.rindex('/')+1] for n in names})
    modes = [p.stat().st_mode for p in paths]
    contents = [p.read_bytes() for p in paths]
    n = len(paths)
    payload = bytearray()
    for i, (filename, mode, body) in enumerate(zip(
            ['.' + f for f in names] + ['TRAILER!!!'], modes + [0], contents + [b'']), 1):
        fields = [i, mode, 0, 0, 1, now, len(body), 0, 1, 0, 0, len(filename)+1, 0]
        payload.extend(('070701' + ''.join(f'{x:08x}' for x in fields) + filename + '\0').encode())
        payload.extend(bytes(-len(payload) % 4))
        payload.extend(body)
        payload.extend(bytes(-len(payload) % 4))
    compressed = gzip.compress(payload, mtime=0)
    deps = [('qt6-qtbase-gui', 12, '6.8'), ('qt6-qtwayland', 0, ''), ('ca-certificates', 0, ''),
            ('libxcb', 0, ''), ('openssl-libs', 0, ''), ('libstdc++', 0, ''), ('glibc', 12, '2.34'),
            ('rpmlib(CompressedFileNames)', 0x100000a, '3.0.4-1'),
            ('rpmlib(FileDigests)', 0x100000a, '4.6.0-1'),
            ('rpmlib(PayloadFilesHavePrefix)', 0x100000a, '4.0-1')]
    main = header(63, {
        100: (8, 'C'), 1000: (6, name), 1001: (6, version), 1002: (6, '1'),
        1004: (9, summary), 1005: (9, summary), 1006: (4, now), 1007: (6, 'localhost'),
        1009: (4, sum(map(len, contents))), 1014: (6, 'LicenseRef-Unspecified AND Apache-2.0'),
        1016: (9, 'Applications/Internet'), 1021: (6, 'linux'), 1022: (6, 'x86_64'),
        1028: (4, list(map(len, contents))), 1030: (3, modes), 1033: (3, [0]*n),
        1034: (4, [now]*n), 1035: (8, [hashlib.sha256(b).hexdigest() for b in contents]),
        1036: (8, ['']*n), 1037: (4, [0]*n), 1039: (8, ['root']*n), 1040: (8, ['root']*n),
        1047: (8, name), 1048: (4, [x[1] for x in deps]), 1049: (8, [x[0] for x in deps]),
        1050: (8, [x[2] for x in deps]), 1095: (4, [1]*n), 1096: (4, list(range(1, n+1))),
        1097: (8, ['']*n), 1112: (4, 8), 1113: (8, version+'-1'),
        1116: (4, [dirs.index(f[:f.rindex('/')+1]) for f in names]),
        1117: (8, [p.name for p in paths]), 1118: (8, dirs), 1124: (6, 'cpio'),
        1125: (6, 'gzip'), 1126: (6, '9'), 1132: (6, 'x86_64-redhat-linux-gnu'),
        5011: (4, 8), 5062: (6, 'utf-8'), 5092: (8, hashlib.sha256(compressed).hexdigest()),
        5093: (4, 8), 5097: (8, hashlib.sha256(payload).hexdigest()),
    })
    signature = header(62, {
        269: (6, hashlib.sha1(main).hexdigest()), 273: (6, hashlib.sha256(main).hexdigest()),
        1000: (4, len(main)+len(compressed)), 1004: (7, hashlib.md5(main+compressed).digest()),
        1007: (4, len(payload)),
    })
    lead = struct.pack('>IBBHH66sHH16x', 0xedabeedb, 3, 0, 0, 1, f'{name}-{version}-1'.encode(), 1, 5)
    output.write_bytes(lead + signature + bytes(-len(signature) % 8) + main + compressed)
