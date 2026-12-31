"""Reads .dro files (version 2), in which DOSBox-X keeps what a program writes to the AdLib card."""
import struct
from pathlib import Path


def read(path: Path) -> list[tuple[int, int, int]]:
    """The writes: (ms since the first note, register, value). The capture starts at the first note, with the registers
    as they are then, and leaves out writes that change nothing."""
    data = path.read_bytes()
    if data[:8] != b"DBRAWOPL" or struct.unpack_from("<HH", data, 8) != (2, 0):
        raise ValueError(f"{path} is not a .dro file of version 2")
    pairs, _, _, _, compression, short_wait, long_wait, count = struct.unpack_from("<IIBBBBBB", data, 12)
    if compression != 0:
        raise ValueError(f"{path} is packed")
    registers = data[26:26 + count]
    ms, writes = 0, []
    for at in range(26 + count, 26 + count + 2 * pairs, 2):
        code, value = data[at], data[at + 1]
        if code == short_wait:
            ms += value + 1
        elif code == long_wait:
            ms += (value + 1) << 8
        else:
            writes.append((ms, registers[code & 0x7F], value))
    return writes
