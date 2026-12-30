#!/usr/bin/env python3
"""Print where the CPU time went.

report.py [--in FUNCTION] [--not FUNCTION] [--lines N] program samples.txt...

self  - the function itself, including inlined code
total - the function and everything it calls

The time spent in libraries is also listed by the function that called them. A
library without frame pointers can hide the caller, then it is the next one above.

--in and --not select the samples taken inside or outside of a function, to look at
one phase only (e.g. --in VQA_Play); both can be repeated.
"""
import argparse
import bisect
import collections
import subprocess


def symbols(program):
    text = subprocess.run(["nm", "-C", "--defined-only", "-n", program],
                          capture_output=True, text=True, check=True).stdout
    table = []
    for line in text.splitlines():
        parts = line.split(" ", 2)
        if len(parts) == 3 and parts[1].lower() in "tw":
            table.append((int(parts[0], 16), parts[2].split("(")[0]))
    return table


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--in", dest="inside", action="append", default=[])
    parser.add_argument("--not", dest="outside", action="append", default=[])
    parser.add_argument("--lines", type=int, default=25)
    parser.add_argument("program")
    parser.add_argument("samples", nargs="+")
    args = parser.parse_args()

    table = symbols(args.program)
    starts = [a for a, _ in table]

    def name(address):
        i = bisect.bisect_right(starts, address) - 1
        # the program is the first object, libraries are far above it
        if i < 0 or address > starts[-1] + 0x10000:
            return "[library]"
        return table[i][1]

    self_time = collections.Counter()
    total_time = collections.Counter()
    library_time = collections.Counter()
    count = everything = 0
    for samples in args.samples:
        with open(samples) as f:
            for line in f:
                chain = line.split()
                library = "[library]"
                if chain and chain[0].startswith("@"):
                    library = "[%s]" % chain.pop(0)[1:].split(".so")[0]
                if not chain:
                    continue
                chain = [int(x, 16) for x in chain]
                everything += 1
                # return addresses point behind the call
                names = [name(chain[0])] + [name(a - 1) for a in chain[1:]]
                if names[0] == "[library]":
                    names[0] = library
                distinct = set(names)
                if any(f not in distinct for f in args.inside):
                    continue
                if any(f in distinct for f in args.outside):
                    continue
                count += 1
                self_time[names[0]] += 1
                total_time.update(distinct)
                if names[0].startswith("["):
                    library_time[next((n for n in names if not n.startswith("[")), "unknown")] += 1

    print("%d of %d samples" % (count, everything))
    if not count:
        return
    print("\n  self  total  function")
    for n, c in self_time.most_common(args.lines):
        print("%5.1f%% %5.1f%%  %s" % (100 * c / count, 100 * total_time[n] / count, n))
    if library_time:
        print("\nlibrary  called from")
        for n, c in library_time.most_common(args.lines // 2):
            print("%6.1f%%  %s" % (100 * c / count, n))
    print("\n total  function")
    for n, c in total_time.most_common(args.lines * 2):
        print("%5.1f%%  %s" % (100 * c / count, n))


main()
