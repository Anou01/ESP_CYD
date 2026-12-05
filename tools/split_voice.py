"""Cut the owner's one-take recording (21 words, ~1 s pause between words) into one WAV per word.

usage: python split_voice.py voice.mp3 out_dir

Expected reading order (21 words):
  ສູນ ໜຶ່ງ ສອງ ສາມ ສີ່ ຫ້າ ຫົກ ເຈັດ ແປດ ເກົ້າ ສິບ ຊາວ ເອັດ ຮ້ອຍ ພັນ ລ້ານ
  ໄດ້ຮັບເງິນໂອນ ກີບ ກະລຸນາສະແກນ ໝົດເວລາ ຂອບໃຈ
Words spoken close together (e.g. "ໜຶ່ງ ສອງ") are split at the quietest point between them.
Output: 16 kHz mono 8-bit WAV, high-passed and loudness-matched so chained words sound even.
"""
import os, sys
import numpy as np
import librosa
import soundfile as sf
from scipy.signal import butter, sosfilt

# One entry per chunk separated by a long (~1 s) pause. A tuple = two words spoken
# close together in one chunk; it is split at the quietest point between them.
CHUNKS = ["0", ("1", "2"), "3", "4", ("5", "6"), "7", "8", ("9", "10"), "20", "et", "100", "1000",
          "1000000", "received", "kip", "scan", "timeout", "thanks"]
NAMES = [n for c in CHUNKS for n in (c if isinstance(c, tuple) else (c,))]
SR = 16000

def segments(y, top_db=30):
    iv = librosa.effects.split(y, top_db=top_db, frame_length=1024, hop_length=256)
    segs = []
    for a, b in iv:
        if segs and a - segs[-1][1] < 0.25 * SR:
            segs[-1][1] = b
        else:
            segs.append([a, b])
    return [s for s in segs if s[1] - s[0] > 0.08 * SR]

def split_at_dip(y, a, b):
    seg = y[a:b]
    hop = 80
    db = librosa.amplitude_to_db(librosa.feature.rms(y=seg, frame_length=400, hop_length=hop)[0], ref=np.max)
    lo, hi = int(len(db) * 0.2), int(len(db) * 0.8)
    k = lo + int(np.argmin(db[lo:hi]))
    return db[k], a + k * hop

def main(src, out):
    y, _ = librosa.load(src, sr=SR, mono=True)
    y = sosfilt(butter(4, 90, "highpass", fs=SR, output="sos"), y)
    chunks = segments(y)
    if len(chunks) != len(CHUNKS):
        sys.exit(f"found {len(chunks)} chunks, expected {len(CHUNKS)} - check pauses in the recording")
    segs = []
    for spec, (a, b) in zip(CHUNKS, chunks):
        if isinstance(spec, tuple):
            depth, cut = split_at_dip(y, a, b)
            print(f"split {spec[0]}/{spec[1]} at {cut / SR:.3f}s ({depth:.0f} dB)")
            segs += [[a, cut], [cut, b]]
        else:
            segs.append([a, b])

    os.makedirs(out, exist_ok=True)
    for name, (a, b) in zip(NAMES, segs):
        a = max(0, a - int(0.02 * SR))
        b = min(len(y), b + int(0.04 * SR))
        finish(y[a:b].copy(), os.path.join(out, name + ".wav"))

def finish(w, path):
    """trim, loudness-match, fade and save one word"""
    w, _ = librosa.effects.trim(w, top_db=35, frame_length=256, hop_length=64)
    w = w * (0.12 / (np.sqrt(np.mean(w ** 2)) + 1e-9))
    peak = np.max(np.abs(w))
    if peak > 0.95:
        w *= 0.95 / peak
    f_in, f_out = int(0.008 * SR), int(0.03 * SR)
    w[:f_in] *= np.linspace(0, 1, f_in)
    w[-f_out:] *= np.linspace(1, 0, f_out)
    sf.write(path, w, SR, subtype="PCM_U8")
    print(f"{os.path.basename(path):14s} {len(w) / SR:4.2f}s")

def single(src, dst):
    """re-record one word: python split_voice.py --word new_9.mp3 sdcard/voice/my/9.wav"""
    y, _ = librosa.load(src, sr=SR, mono=True)
    y = sosfilt(butter(4, 90, "highpass", fs=SR, output="sos"), y)
    finish(y, dst)

if __name__ == "__main__":
    if sys.argv[1] == "--word":
        single(sys.argv[2], sys.argv[3])
    else:
        main(sys.argv[1], sys.argv[2])
