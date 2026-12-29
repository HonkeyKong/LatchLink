#!/usr/bin/env python3
"""Fail if core 1's console loop can reach flash.

Walks the calls out of console_loop in the linked firmware and rejects any
instruction or literal at a flash address. See src/core/console_ram.h.
"""
import re
import subprocess
import sys

ROOT = "console_loop"
FLASH = range(0x10000000, 0x15000000)  # XIP and its uncached aliases
RAM = range(0x20000000, 0x20042000)

FUNCTION = re.compile(r"^([0-9a-f]{8}) <(.+)>:$")
INSTRUCTION = re.compile(r"^\s*([0-9a-f]+):\t[0-9a-f ]+\t(\S+)\s*(.*)$")
BRANCH = re.compile(r"^(?:b|bl|b[a-z]{2})(?:\.n|\.w)?$")
TARGET = re.compile(r"^([0-9a-f]+) <")


def parse(objdump, elf):
    text = subprocess.run([objdump, "-d", elf], check=True, capture_output=True,
                          text=True).stdout
    functions = {}
    body = None
    for line in text.splitlines():
        if match := FUNCTION.match(line):
            body = []
            functions[int(match[1], 16)] = (match[2], body)
        elif body is not None and (match := INSTRUCTION.match(line)):
            body.append((int(match[1], 16), match[2], match[3]))
    return functions


def main():
    functions = parse(sys.argv[1], sys.argv[2])
    starts = sorted(functions)

    def containing(address):
        return max((s for s in starts if s <= address), default=None)

    pending = [a for a, (name, _) in functions.items() if name == ROOT]
    if len(pending) != 1:
        sys.exit(f"{ROOT}: expected one symbol, found {len(pending)}")
    seen = set()
    errors = []
    while pending:
        start = pending.pop()
        if start in seen:
            continue
        seen.add(start)
        name, body = functions[start]
        if start not in RAM:
            errors.append(f"{name} is at {start:#x}, not in RAM")
            continue
        for address, op, args in body:
            if op == ".word":
                value = int(args.split()[0], 16)
                if value in FLASH:
                    errors.append(f"{name} refers to flash address {value:#x}")
                elif value in RAM and value & 1 and value - 1 in functions:
                    pending.append(value - 1)  # reached through a register
            elif BRANCH.match(op) and (match := TARGET.match(args)):
                pending.append(containing(int(match[1], 16)))

    if errors:
        sys.exit("core 1 would touch flash:\n  " + "\n  ".join(sorted(set(errors))))
    names = ", ".join(sorted(functions[a][0] for a in seen))
    print(f"core 1 runs from RAM: {names}")


if __name__ == "__main__":
    main()
