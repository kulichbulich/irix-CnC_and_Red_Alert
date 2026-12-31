#!/usr/bin/env python3
"""Collect the data files for tdsdl from the discs of Tiberian Dawn for Windows 95.

    td-disc-data.py <output directory> <disc> [<other disc>]

A disc is a directory with the contents of the CD: a mounted disc or image, or
an unpacked one. The installer of the original has some of the files in
INSTALL/SETUP.Z, an InstallShield 3 archive. GENERAL.MIX (missions) and
MOVIES.MIX exist on both discs with different contents. The game cannot change
discs, so with two discs they are merged and both campaigns can be played.
"""
import mmap
import os
import shutil
import struct
import sys

FROM_SETUP = ('CCLOCAL.MIX', 'CONQUER.INI', 'DESEICNH.MIX', 'SPEECH.MIX', 'TEMPICNH.MIX',
              'TRANSIT.MIX', 'UPDATE.MIX', 'UPDATEC.MIX', 'WINTICNH.MIX')
FROM_DISC = ('CONQUER.MIX', 'DESERT.MIX', 'SCORES.MIX', 'SOUNDS.MIX', 'TEMPERAT.MIX', 'WINTER.MIX',
             'SIZZLE.VQA', 'SIZZLE.VQP', 'SIZZLE2.VQA', 'SIZZLE2.VQP')
MERGED = ('GENERAL.MIX', 'MOVIES.MIX')


def find(directory, *names):
    """The path of a file, whatever the case of its name on this disc is."""
    for name in names:
        for entry in os.listdir(directory):
            if entry.upper().split(';')[0] == name:
                directory = os.path.join(directory, entry)
                break
        else:
            sys.exit('%s: no %s' % (directory, name))
    return directory


# Code lengths of the "implode" method of the PKWARE Data Compression Library,
# as (number of symbols - 1) * 16 + length.
LITERALS = bytes.fromhex('0b7c0807 1c07bc0d 4c040a08 0c0a0c0a 08170809 07060708 07063708 17180c0b'
                         '07090b0c 06071605 0718060b 09060716 070b2607 0908190b 080b090c 080c0526'
                         '0526050b 07050615 060a3508 07180a1b 2cfdfdfd fcfcfc0d 0c2d0c2d 0c3d0c2d'
                         '2cad')
LENGTHS = bytes.fromhex('02232435 2617')
DISTANCES = bytes.fromhex('021435e6 f797f8')
LENGTH_BASE = (3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264)
LENGTH_BITS = (0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8)


def code_table(packed):
    """A table that gives (symbol, length) for the next 13 bits of the input."""
    lengths = [byte & 15 for byte in packed for _ in range((byte >> 4) + 1)]
    table = [None] * 8192
    code = 0
    for length in range(1, 14):
        for symbol, bits in enumerate(lengths):
            if bits == length:
                # the bits of a code are inverted, and its first bit comes first
                start = int(format(code ^ ((1 << length) - 1), '0%db' % length)[::-1], 2)
                for index in range(start, 8192, 1 << length):
                    table[index] = (symbol, length)
                code += 1
        code <<= 1
    return table


LITERAL_TABLE, LENGTH_TABLE, DISTANCE_TABLE = map(code_table, (LITERALS, LENGTHS, DISTANCES))


def explode(data):
    """Unpack a file that was packed with the "implode" method."""
    coded_literals, dictionary_bits = data[0], data[1]
    if coded_literals > 1 or not 4 <= dictionary_bits <= 6:
        raise ValueError('not imploded')
    out = bytearray()
    position, buffer, count = 2, 0, 0
    while True:
        if count < 40:      # more than one round needs
            buffer |= int.from_bytes(data[position:position + 32], 'little') << count
            position += 32
            count += 256
        if not buffer & 1:
            if coded_literals:
                symbol, bits = LITERAL_TABLE[buffer >> 1 & 8191]
            else:
                symbol, bits = buffer >> 1 & 255, 8
            out.append(symbol)
            buffer >>= bits + 1
            count -= bits + 1
            continue
        symbol, bits = LENGTH_TABLE[buffer >> 1 & 8191]
        bits += 1
        length = LENGTH_BASE[symbol] + (buffer >> bits & (1 << LENGTH_BITS[symbol]) - 1)
        bits += LENGTH_BITS[symbol]
        if length == 519:
            return bytes(out)
        symbol, used = DISTANCE_TABLE[buffer >> bits & 8191]
        bits += used
        low = 2 if length == 2 else dictionary_bits
        distance = (symbol << low | buffer >> bits & (1 << low) - 1) + 1
        buffer >>= bits + low
        count -= bits + low
        start = len(out) - distance
        if start < 0 or position > len(data) + 64:
            raise ValueError('damaged data')
        while length > 0:   # source and target may overlap
            piece = out[start:start + length]
            out += piece
            length -= len(piece)


def setup_files(path, wanted):
    """Yield (name, contents) of the wanted files of an InstallShield 3 archive."""
    with open(path, 'rb') as file:
        data = file.read()
    if data[:4] != b'\x13\x5d\x65\x8c':
        sys.exit('%s: not an InstallShield 3 archive' % path)
    entry, = struct.unpack_from('<I', data, 41)
    directories, = struct.unpack_from('<H', data, 49)
    files = 0
    for _ in range(directories):
        count, size = struct.unpack_from('<HH', data, entry)
        files += count
        entry += size
    start = 255
    for _ in range(files):
        size, packed = struct.unpack_from('<II', data, entry + 3)
        name = data[entry + 30:entry + 30 + data[entry + 29]].decode('latin-1').upper()
        if name in wanted:
            contents = explode(data[start:start + packed])
            if len(contents) != size:
                sys.exit('%s: %s is damaged' % (path, name))
            yield name, contents
        start += packed
        entry += struct.unpack_from('<H', data, entry + 23)[0]


def merge(output, paths):
    """Write a MIX file with the files of all given ones; the first one wins."""
    entries = {}
    for path in paths:
        with open(path, 'rb') as file:
            data = memoryview(mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ))
        count, size = struct.unpack_from('<hi', data)
        start = 6 + 12 * count
        if start + size != len(data):
            sys.exit('%s: damaged' % path)
        for index in range(count):
            key, offset, length = struct.unpack_from('<iii', data, 6 + 12 * index)
            entries.setdefault(key, data[start + offset:start + offset + length])
    with open(output, 'wb') as file:
        file.write(struct.pack('<hi', len(entries), sum(map(len, entries.values()))))
        offset = 0
        for key in sorted(entries):     # the game searches with bisection
            file.write(struct.pack('<iii', key, offset, len(entries[key])))
            offset += len(entries[key])
        for key in sorted(entries):
            file.write(entries[key])


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit('usage: %s <output directory> <disc> [<other disc>]' % sys.argv[0])
    output, discs = sys.argv[1], sys.argv[2:]
    os.makedirs(output, exist_ok=True)
    missing = set(FROM_SETUP)
    for name, contents in setup_files(find(discs[0], 'INSTALL', 'SETUP.Z'), FROM_SETUP):
        print(name)
        with open(os.path.join(output, name), 'wb') as file:
            file.write(contents)
        missing.discard(name)
    if missing:
        sys.exit('SETUP.Z has no ' + ', '.join(sorted(missing)))
    for name in FROM_DISC:
        print(name)
        shutil.copyfile(find(discs[0], name), os.path.join(output, name))
    for name in MERGED:
        print(name)
        merge(os.path.join(output, name), [find(disc, name) for disc in discs])


if __name__ == '__main__':
    main()
