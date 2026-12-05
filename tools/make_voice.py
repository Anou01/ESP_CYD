"""Generate Lao voice clips for CYD Pay (one word per file) -> sdcard/voice/ai/*.wav
usage: python make_voice.py <out_dir> [voice]
"""
import asyncio, os, subprocess, sys, tempfile
import edge_tts

WORDS = {
    "0": "ສູນ", "1": "ໜຶ່ງ", "2": "ສອງ", "3": "ສາມ", "4": "ສີ່", "5": "ຫ້າ",
    "6": "ຫົກ", "7": "ເຈັດ", "8": "ແປດ", "9": "ເກົ້າ",
    "10": "ສິບ", "20": "ຊາວ", "et": "ເອັດ",
    "100": "ຮ້ອຍ", "1000": "ພັນ", "1000000": "ລ້ານ",
    "kip": "ກີບ", "baht": "ບາດ",
    "received": "ໄດ້ຮັບເງິນໂອນ", "thanks": "ຂອບໃຈຫຼາຍໆ",
    "scan": "ກະລຸນາສະແກນ", "timeout": "ໝົດເວລາ",
}

async def main(out, voice):
    os.makedirs(out, exist_ok=True)
    tmp = tempfile.mkdtemp()
    for name, text in WORDS.items():
        mp3 = os.path.join(tmp, name + ".mp3")
        wav = os.path.join(out, name + ".wav")
        if os.path.exists(wav):
            continue
        for attempt in range(6):
            try:
                await edge_tts.Communicate(text, voice, rate="+10%").save(mp3)
                break
            except Exception as e:
                print("retry", name, type(e).__name__)
                await asyncio.sleep(3 + attempt * 3)
        else:
            raise SystemExit("TTS failed for " + name)
        await asyncio.sleep(1)
        # trim silence at both ends, normalise loudness, 16 kHz mono unsigned 8-bit PCM
        af = ("silenceremove=start_periods=1:start_threshold=-45dB,areverse,"
              "silenceremove=start_periods=1:start_threshold=-45dB,areverse,"
              "loudnorm=I=-14:TP=-1.0,afade=t=out:st=0:d=0.01:curve=tri")
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", mp3, "-af", af,
                        "-ar", "16000", "-ac", "1", "-c:a", "pcm_u8", wav], check=True)
        print(f"{name:8s} {text:12s} {os.path.getsize(wav):6d} bytes")

asyncio.run(main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "lo-LA-KeomanyNeural"))
