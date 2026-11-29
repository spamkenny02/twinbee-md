"""Prépare des effets VGM Mega Drive pour les voies PCM d'XGM2."""

import argparse
import ctypes as ct
from pathlib import Path
import re
from struct import unpack_from
import wave

RENDER_RATE = 44100
PCM_RATE = 13300
HALF_RATE = PCM_RATE // 2
# Les effets courts en jeu gardent le plein débit. Les autres occupent moins de ROM.
FULL_RATE_IDS = {0x17, 0x1B}


def load_gme(path):
    lib = ct.CDLL(path)
    lib.gme_open_data.argtypes = (ct.c_char_p, ct.c_long, ct.POINTER(ct.c_void_p), ct.c_int)
    lib.gme_start_track.argtypes = (ct.c_void_p, ct.c_int)
    lib.gme_play.argtypes = (ct.c_void_p, ct.c_int, ct.POINTER(ct.c_int16))
    lib.gme_delete.argtypes = (ct.c_void_p,)
    for fn in (lib.gme_open_data, lib.gme_start_track, lib.gme_play):
        fn.restype = ct.c_char_p
    lib.gme_delete.restype = None
    return lib


def render(lib, data):
    if data[:4] != b"Vgm ":
        raise ValueError("Fichier VGM invalide")
    # Le compteur de durée est exprimé en échantillons à 44,1 kHz.
    count = unpack_from("<I", data, 0x18)[0]
    if not 0 < count <= RENDER_RATE * 30:
        raise ValueError("Durée VGM invalide pour un bruitage")
    handle = ct.c_void_p()

    def check(error):
        if error:
            raise ValueError(error.decode())
    check(lib.gme_open_data(data, len(data), ct.byref(handle), RENDER_RATE))
    try:
        check(lib.gme_start_track(handle, 0))
        stereo = (ct.c_int16 * (2 * count))()
        check(lib.gme_play(handle, len(stereo), stereo))
        return [(stereo[i] + stereo[i + 1]) / 2 for i in range(0, len(stereo), 2)]
    finally:
        lib.gme_delete(handle)


def mix_sample(src, rate, shot):
    peak = max(map(abs, src))
    if peak < 64:
        return None
    cutoff = max(64, peak / 100)
    loud = [i for i, value in enumerate(src) if abs(value) >= cutoff]
    if not loud:
        return None
    a, b = max(0, loud[0] - 128), min(len(src), loud[-1] + 250)
    src = src[a:b]

    # Moyenne des échantillons couverts par une période de sortie.
    step = RENDER_RATE / rate
    cumulative = [0.0]
    for value in src:
        cumulative.append(cumulative[-1] + value)

    def integral(t):
        i = min(int(t), len(src))
        return cumulative[i] + (src[i] * (t - i) if i < len(src) else 0)

    result = [(integral((i + 1) * step) - integral(i * step)) / step
              for i in range(int(len(src) / step))]
    if not result:
        return None
    gain = (11000 if shot else 21500) / max(map(abs, result))
    fade = min(24, len(result) // 2)
    if fade:
        for i in range(fade):
            result[i] *= i / fade
            result[-1 - i] *= i / fade
    return result, gain


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("libgme")
    parser.add_argument("vgm_dir", type=Path)
    parser.add_argument("project", type=Path)
    args = parser.parse_args()
    lib = load_gme(args.libgme)
    res_dir = args.project / "res"
    dest = res_dir / "sfx_vgm_pcm"
    dest.mkdir(exist_ok=True)
    option = (args.project / "src/option.c").read_text(encoding="utf-8")
    ids = set(int(i, 16) for i in re.findall(r"0x([\dA-F]+)", option.split("optSoundId[0x3F] = {", 1)[1].split("};", 1)[0]))
    resources, entries = [], []
    for vgm in sorted(args.vgm_dir.glob("SFX_*.vgm")):
        suffix = vgm.stem[4:]
        number = int(suffix, 16)
        if number not in ids or number in (0x0B, 0x3E):
            continue
        rate = PCM_RATE if number in FULL_RATE_IDS else HALF_RATE
        src = render(lib, vgm.read_bytes())
        if number == 0x2B:  # Extrait du test sonore pour garder la ROM sous 4 Mio.
            src = src[:3 * RENDER_RATE]
        mixed = mix_sample(src, rate, number == 0x17)
        if mixed is None:
            print(f"{suffix}: fichier silencieux")
            continue
        sample, gain = mixed
        with wave.open(str(dest / f"sfx_{suffix}.wav"), "wb") as out:
            out.setparams((1, 2, rate, 0, "NONE", "not compressed"))
            out.writeframes(b"".join(int(round(value * gain)).to_bytes(2, "little", signed=True) for value in sample))
        resources.append(f'WAV sfx_pack_{suffix} "sfx_vgm_pcm/sfx_{suffix}.wav" XGM2 {rate}\n')
        entries.append(f'    SFX_SAMPLE({suffix}, {"TRUE" if rate == HALF_RATE else "FALSE"}),\n')
        print(f"{suffix}: {len(sample) / rate:.2f} s, {rate} Hz")
    (res_dir / "sfx.res").write_text("".join(resources), encoding="ascii")
    (args.project / "src/sfx_pack.h").write_text("// Généré par tools/prepare_sfx_vgm.py.\n" + "".join(entries), encoding="utf-8")


if __name__ == "__main__":
    main()
