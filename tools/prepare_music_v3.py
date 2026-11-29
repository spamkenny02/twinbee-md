"""Prépare les écritures DAC du pack musical V3 pour le compilateur XGM2 SGDK."""

import argparse
from bisect import bisect_right
from pathlib import Path
from struct import pack, pack_into, unpack_from

VGM_RATE = 44100
PCM_RATE = 6650
VGM_FRAME = 735
DAC_STEP = 19


def prepare(data):
    if data[:4] != b"Vgm ":
        raise ValueError("Signature VGM absente")
    start = 0x34 + unpack_from("<I", data, 0x34)[0]
    loop = unpack_from("<I", data, 0x1C)[0]
    loop = loop + 0x1C if loop else None
    gd3 = unpack_from("<I", data, 0x14)[0]
    gd3 = gd3 + 0x14 if gd3 else None
    offset = start
    tick = 0
    events = []
    segments = []
    samples = []
    loop_tick = None

    while offset < len(data):
        if offset == loop:
            if samples:
                segments.append(samples)
                samples = []
            loop_tick = tick
        command = data[offset]
        if command == 0x66:
            break
        if command in (0x50, 0x52, 0x53):
            size = 2 if command == 0x50 else 3
            raw = data[offset:offset + size]
            if raw[:2] == b"\x52\x2a":
                if samples and tick - samples[-1][0] >= VGM_FRAME:
                    segments.append(samples)
                    samples = []
                samples.append((tick, raw[2]))
            else:
                events.append((tick, raw))
        elif command == 0x61:
            size = 3
            tick += unpack_from("<H", data, offset + 1)[0]
        elif command in (0x62, 0x63):
            size = 1
            tick += 735 if command == 0x62 else 882
        elif 0x70 <= command <= 0x7F:
            size = 1
            tick += (command & 15) + 1
        else:
            raise ValueError(f"Commande VGM {command:#04x} inattendue à {offset:#x}")
        offset += size
    if data[offset:offset + 1] != b"\x66" or (loop is not None and loop_tick is None):
        raise ValueError("Fin ou marqueur de boucle VGM invalide")
    if samples:
        segments.append(samples)

    bank = bytearray()
    for segment in segments:
        if len(segment) < 2 or all(level == 128 for _, level in segment):
            continue
        times, values = zip(*segment)
        first, last = times[0], times[-1]
        count = ((last - first + DAC_STEP) * PCM_RATE + VGM_RATE - 1) // VGM_RATE
        start_pos = len(bank)
        for n in range(count):
            time = first + n * VGM_RATE / PCM_RATE
            left = bisect_right(times, time) - 1
            if left == len(times) - 1:
                level = values[left]
            else:
                fraction = (time - times[left]) / (times[left + 1] - times[left])
                level = round(values[left] + fraction * (values[left + 1] - values[left]))
            bank.append(level)
        events.append((first, b"\x93\x00" + pack("<IBI", start_pos, 1, count)))

    stream = bytearray(data[:start])
    if bank:
        stream += b"\x67\x66\x00" + pack("<I", len(bank)) + bank
        stream += b"\x90\x00\x02\x00\x2a\x91\x00\x00\x01\x00"
        stream += b"\x92\x00" + pack("<I", PCM_RATE)
    if loop_tick is not None:
        events.insert(0, (loop_tick, None))
    events.append((tick, b"\x66"))

    previous = 0
    for time, raw in sorted(events, key=lambda item: item[0]):
        wait = time - previous
        while wait:
            step = min(wait, 65535)
            stream += b"\x61" + pack("<H", step)
            wait -= step
        previous = time
        if raw is None:
            pack_into("<I", stream, 0x1C, len(stream) - 0x1C)
        else:
            stream += raw
    if gd3 is not None:
        pack_into("<I", stream, 0x14, len(stream) - 0x14)
        stream += data[gd3:]
    if bank:
        pack_into("<I", stream, 8, 0x160)
    pack_into("<I", stream, 4, len(stream) - 4)
    return stream


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    args.destination.write_bytes(prepare(args.source.read_bytes()))
