"""Debug: 808 Boom's pitch by zero crossings, rest and Vibrato at 1, note 48 (C1 under the oct=-2)."""
import os, sys
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import meas as M
B = L.blocks(os.path.join(HERE, "orig"))
t = B[("Engine Room", "808 Boom")]["text"]
for m in (None, 4):
    sr, x = M.var_render(t, m, notes=[(48, 0.6, 4.0, 100)])
    mono = x.mean(1).astype(np.float64)
    seg = mono[int(0.6 * sr):int(2.0 * sr)]
    lv = [20 * np.log10(np.sqrt((seg[i:i + 2400] ** 2).mean()) + 1e-12) for i in range(0, len(seg) - 2400, 9600)]
    sp = np.abs(np.fft.rfft(seg[int(0.2 * sr):] * np.hanning(len(seg) - int(0.2 * sr))))
    fr = np.fft.rfftfreq(len(seg) - int(0.2 * sr), 1 / sr)
    pk = fr[np.argsort(sp)[-5:]]
    y = signal.sosfiltfilt(signal.butter(4, 60, "low", fs=sr, output="sos"), seg)
    s = np.nonzero((y[:-1] < 0) & (y[1:] >= 0))[0]
    per = np.diff(s) / sr
    print(m, "levels", np.round(lv, 1), "peaks", np.round(pk, 1), "f from crossings", np.round(1 / per[:40], 1))
