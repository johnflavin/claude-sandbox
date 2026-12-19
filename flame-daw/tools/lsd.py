"""Crude objective comparison of encodes against the original: log-spectral distance
(lower is closer) and how much energy above 12 kHz survives. Not a perceptual metric.

usage: python3 lsd.py original.wav encode1.mp3 [encode2.mp3 ...]   (needs ffmpeg and numpy)"""
import os, subprocess, sys
import numpy as np

def pcm(path):
    raw = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-i", path,
                          "-ac", "2", "-ar", "44100", "-f", "f32le", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).reshape(-1, 2).mean(axis=1)

def align(ref, x):
    n = 1 << 16
    c = np.fft.irfft(np.fft.rfft(ref[:n], 2 * n) * np.conj(np.fft.rfft(x[:n], 2 * n)))
    lag = int(np.argmax(np.abs(np.r_[c[-4000:], c[:4000]]))) - 4000
    x = x[-lag:] if lag < 0 else np.r_[np.zeros(lag, np.float32), x]
    m = min(len(ref), len(x)); return ref[:m], x[:m], lag

def spec(x, n=2048, hop=512):
    w = np.hanning(n); fr = np.lib.stride_tricks.sliding_window_view(x, n)[::hop] * w
    return np.abs(np.fft.rfft(fr, axis=1)) ** 2

ref = pcm(sys.argv[1])
freqs = np.fft.rfftfreq(2048, 1 / 44100); band = freqs <= 20000; hf = freqs >= 12000
def act(R): return 10*np.log10(R.sum(1)+1e-20) > 10*np.log10(R.sum(1).max()) - 50
print(f"{'file':28s} {'kbps':>5s} {'LSD dB':>7s} {'>12kHz energy kept':>19s}")
for f in sys.argv[2:]:
    r, x, lag = align(ref, pcm(f)); Sr, Sx = spec(r), spec(x); a = act(Sr); A, B = Sr[a], Sx[a]
    lsd = np.mean(np.sqrt(np.mean((10*np.log10(A[:, band]+1e-10) - 10*np.log10(B[:, band]+1e-10))**2, axis=1)))
    kept = B[:, hf].sum() / A[:, hf].sum()
    kbps = 8 * os.path.getsize(f) / (len(x) / 44100) / 1000
    print(f"{f:28s} {kbps:5.0f} {lsd:7.2f} {kept:18.0%}")
