"""Recognize an explicit bench recording with a local Vosk model."""
import argparse
from array import array
import getpass
import io
import json
from pathlib import Path
import time
from urllib.error import URLError
from urllib.parse import urlencode, urlsplit
from urllib.request import Request, urlopen
import wave


def pcm_at_16khz(wav_data):
    with wave.open(io.BytesIO(wav_data), "rb") as source:
        rate = source.getframerate()
        if source.getnchannels() != 1 or source.getsampwidth() != 2 or not 4000 <= rate <= 48000:
            raise ValueError("Expected a mono, 16-bit bench recording between 4 kHz and 48 kHz")
        samples = array("h", source.readframes(source.getnframes()))
    if not samples or rate == 16000:
        return samples.tobytes()
    output = array("h")
    for index in range(len(samples) * 16000 // rate):
        base, fraction = divmod(index * rate, 16000)
        next_sample = samples[min(base + 1, len(samples) - 1)]
        output.append((samples[base] * (16000 - fraction) + next_sample * fraction) // 16000)
    return output.tobytes()


def is_hi(words):
    return (len(words) == 1 and words[0].get("word") == "hi"
            and words[0].get("conf", 0) >= 0.70)


def recognize(model, wav_data):
    from vosk import KaldiRecognizer

    recognizer = KaldiRecognizer(model, 16000, json.dumps(["hi", "[unk]"]))
    recognizer.SetWords(True)
    pcm = pcm_at_16khz(wav_data)
    words = []
    for position in range(0, len(pcm), 4000):
        if recognizer.AcceptWaveform(pcm[position:position + 4000]):
            words.extend(json.loads(recognizer.Result()).get("result", []))
    words.extend(json.loads(recognizer.FinalResult()).get("result", []))
    return is_hi(words)


def watch(base, key, model):
    def request(path, fields=None):
        data = urlencode(fields).encode() if fields is not None else None
        headers = {"X-Hexapod-Key": key}
        with urlopen(Request(base + path, data=data, headers=headers), timeout=6) as response:
            return response.read(128_000)

    last_error = ""
    while True:
        try:
            state = json.loads(request("/api/status"))
            job = state["mic"]["voiceJob"]
            if job and not state["servo"]["armed"] and state["voice"]["id"] != job:
                hit = recognize(model, request(f"/api/recording?id={job}"))
                request("/api/action", {"command": "voice-result", "id": job, "hi": int(hit)})
                print(f"Recording {job}: {'Hi' if hit else 'no match'}", flush=True)
            last_error = ""
        except (OSError, URLError, ValueError) as error:
            if str(error) != last_error:
                last_error = str(error)
                print(last_error, flush=True)
        time.sleep(0.75)


def main():
    from vosk import Model, SetLogLevel

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", required=True, type=Path, help="Extracted local Vosk model")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--url", help="ESP32 dashboard URL on the bench LAN")
    mode.add_argument("--wav", type=Path, help="Check one WAV file without a board")
    args = parser.parse_args()
    SetLogLevel(-1)
    model = Model(str(args.model))
    if args.wav:
        print("Hi" if recognize(model, args.wav.read_bytes()) else "No match")
        return

    url = urlsplit(args.url)
    if url.scheme != "http" or not url.hostname or url.username or url.password:
        parser.error("Specify the board's local http:// address")
    key = getpass.getpass("ESP32 control key: ").strip()
    if len(key) != 32 or any(c not in "0123456789abcdef" for c in key):
        parser.error("Copy the 32 lowercase hex characters from the UART monitor")
    try:
        watch(args.url.rstrip("/"), key, model)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
