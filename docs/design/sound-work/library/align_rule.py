"""The rule for lining up a stereo recording's two channels, as the packer is to apply it (written to be ported).

Per style (one manifest), over its stereo recordings, on the integers as decoded (no gain, no filtering):

  1. For each recording, c(d) for every whole lag d in [-M, M], M = round(0.003 * rate):
         c(d) = sum_n l[n] * r[n + d] / sqrt(sum l^2 * sum r^2)      (sums over the frames where both exist)
     d > 0 means the right channel lags (its sound arrives d frames after the left's).
  2. best(rec) = the d with the largest c(d) (the first one on a tie, scanning from -M up).
  3. The style's reference lag: m = the median of best(rec) over the style's stereo recordings (the lower middle
     value when their count is even); if at least 75 % of the recordings have |best(rec) - m| <= round(0.00025 * rate)
     the style was played from one place and its reference is m; otherwise its reference is 0.
  4. Candidates for a recording: the lags d with -M < d < M that are local maxima of c (c(d) >= c(d-1) and
     c(d) >= c(d+1)) with c(d) >= max over all lags of c - 0.02; none: the recording stays. A held tone's correlation
     repeats every period, so these are one delay and its period copies, equally good in mono; the chosen one is the
     candidate nearest the reference (ties: the smaller |d|, then the negative one).
  5. The recording moves when that shift lowers its mono loss by at least 0.5 dB, where
         loss(y) = -10 log10( sum((yl + yr)/2)^2 / ((sum yl^2 + sum yr^2) / 2) ).
  6. Moving: the lagging channel moves |d| frames earlier (d > 0: the right; d < 0: the left), integers copied as they
     are; its last |d| frames become 0. The other channel, the frame count, the loop points, fade and every manifest
     field stay as they are.
"""
import numpy as np


def xcorr_curve(l, r, maxlag):
    """c(d) for d in [-maxlag, maxlag], normalised by the whole channels' energies (exact, by FFT)."""
    n = len(l)
    nfft = 1 << int(np.ceil(np.log2(2 * n)))
    cc = np.fft.irfft(np.fft.rfft(r, nfft) * np.conj(np.fft.rfft(l, nfft)), nfft)
    v = np.concatenate([cc[nfft - maxlag:], cc[:maxlag + 1]])
    return np.arange(-maxlag, maxlag + 1), v / np.sqrt(max(float(np.dot(l, l)) * float(np.dot(r, r)), 1e-300))


def best_lag(lags, c):
    return int(lags[int(np.argmax(c))])


def style_reference(bests, rate):
    """Step 3: the median of the recordings' best lags when 75 % sit within 0.25 ms of it, else 0."""
    if not bests:
        return 0, False
    s = sorted(bests)
    m = s[(len(s) - 1) // 2]
    tol = int(round(0.00025 * rate))
    near = sum(1 for b in bests if abs(b - m) <= tol)
    return (m, True) if near >= 0.75 * len(bests) else (0, False)


def candidates(lags, c, tie=0.02):
    n = len(c)
    top = float(c.max())
    out = []
    for i in range(1, n - 1):  # interior only: a curve still rising at +-3 ms has no peak there
        if c[i] >= c[i - 1] and c[i] >= c[i + 1] and c[i] >= top - tie:
            out.append(int(lags[i]))
    return out


def choose(cands, reference):
    if not cands:
        return 0
    return min(cands, key=lambda d: (abs(d - reference), abs(d), d > 0))
