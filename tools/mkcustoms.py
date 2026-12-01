#!/usr/bin/env python3
"""mkcustoms.py : voix du logo 5 Customs (MP3 TTS) -> md/twinbee/res/customs_voice.wav

PCM 8 bits mono a 13 300 Hz (debit XGM2 plein), en une seule etape de reechantillonnage et de quantification :
  filtrage (passe-haut 90 Hz, passe-bas 6,3 kHz < Nyquist 6,65 kHz), leger renfort des aigus (+3 dB > 2,5 kHz),
  compression lente optionnelle (modes naturel / leger / fort ; une compression rapide ou la saturation rendent la voix robotique), dither triangulaire, longueur completee a un multiple de 256 octets (exigence du pilote XGM2).
Usage : python3 tools/mkcustoms.py [source.mp3] [sortie.wav|sortie.raw] [naturel|leger|fort]
        sortie .raw = mode HQ (debit HQ_RATE, 22500 Hz par defaut, octets non signes bruts)
"""
import os, subprocess, sys, wave
import numpy as np

SRC = sys.argv[1] if len(sys.argv) > 1 else 'extract/customs_voice_src.mp3'
OUT = sys.argv[2] if len(sys.argv) > 2 else 'md/twinbee/res/customs_voice.wav'
MODE = sys.argv[3] if len(sys.argv) > 3 else 'leger'
HQ = OUT.endswith('.raw')   # mode haute qualite : octets bruts non signes joues par boucle 68000 sur le DAC (voir mus.c)
RATE = int(os.environ.get('HQ_RATE', '22500')) if HQ else 13300
# dosages : (acompressor, ecretage des crêtes les plus rares en %)
#   naturel : aucune compression (rms ~25, facteur de crête ~14 dB) ; leger : compression lente 2:1 ; fort : 3:1
MODES = {
    'naturel': ('', 0.0),
    'leger':   ('acompressor=threshold=0.10:ratio=2:attack=25:release=300:makeup=1,', 0.15),
    'fort':    ('acompressor=threshold=0.08:ratio=3:attack=15:release=250:makeup=1,', 0.3),
}
comp, clip_pct = MODES[MODE]
af = ('highpass=f=90,lowpass=f=%d,' % (int(os.environ.get('HQ_LP', '7500')) if HQ else 6300) + 'treble=g=3:f=2500:t=s,' + comp + f'aresample={RATE}:resampler=soxr')
raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', SRC, '-af', af, '-ac', '1', '-f', 'f32le', '-'],
                     capture_output=True, check=True).stdout
x = np.frombuffer(raw, dtype='<f4').astype(np.float64)

# retire le silence de tete / queue (10 ms avant, 30 ms apres la parole)
idx = np.where(np.abs(x) > 0.01 * np.abs(x).max())[0]
x = x[max(0, idx[0] - int(0.01 * RATE)): idx[-1] + int(0.03 * RATE)]

# normalisation : le percentile (100 - clip_pct) des crêtes est amene a 0,985 ; les rares crêtes au-dessus sont ecretees
ref = np.percentile(np.abs(x), 100 - clip_pct) if clip_pct else np.abs(x).max()
y = np.clip(x / ref * 0.985, -0.985, 0.985)
rng = np.random.default_rng(1)
q = y * 127 + (rng.random(len(y)) - rng.random(len(y)))          # dither triangulaire +-1 LSB
s8 = np.clip(np.round(q), -127, 127).astype(np.int8)
pad = 0 if HQ else (-len(s8)) % 256
s8 = np.concatenate([s8, np.zeros(pad, np.int8)])

u8 = (s8.astype(np.int16) + 128).astype(np.uint8).tobytes()
if HQ:
    # longueur paire (rescomp complete les BIN impairs avec un 0x00 = minimum du DAC = claquement) et retour au centre (0x80)
    u8 += b'\x80' * (2 + len(u8) % 2)
    open(OUT, 'wb').write(u8)
else:
    w = wave.open(OUT, 'wb'); w.setnchannels(1); w.setsampwidth(1); w.setframerate(RATE); w.writeframes(u8); w.close()
v = s8[:len(s8) - pad].astype(float)
print(f'{OUT}: {len(s8)} echantillons ({len(s8) / RATE:.3f} s, {pad} de bourrage), pic {int(np.abs(v).max())}, rms {v.std():.1f}, '
      f'SNR quantif {10 * np.log10(np.mean((y*127)**2) / np.mean((v - y*127)**2)):.1f} dB')
