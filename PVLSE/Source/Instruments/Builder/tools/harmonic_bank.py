"""Fit time-varying harmonic oscillators and noise-band amplitudes to an anonymous WAV bank."""
import argparse
import csv
import io
import struct
import warnings
import zipfile
from math import gcd
import numpy as np
from scipy import signal
from scipy.io import wavfile
from scipy.ndimage import gaussian_filter1d, median_filter

RATE = 16000
FRAMES = 32
SIZE = 128

def measure(x, rate):
    if x.dtype.kind == 'u':
        x = (x.astype(float) - 128) / 128
    elif x.dtype.kind == 'i':
        x = x.astype(float) / 2**(x.dtype.itemsize * 8 - 1)
    if x.ndim == 2:
        mid = x.mean(axis=1)
        x = mid if np.linalg.norm(mid) > .15 * np.linalg.norm(x[:, 0]) else x[:, 0]
    ratio = gcd(RATE, rate)
    x = np.nan_to_num(signal.resample_poly(x, RATE//ratio, rate//ratio))
    active = np.flatnonzero(abs(x) > max(1e-7, max(abs(x), default=0)*.008))
    if len(active):
        x = x[max(0,active[0]-4):active[-1]+1]
    x = np.pad(x[:int(RATE*2.35)], (0,max(0,800-len(x))))
    x /= max(.02, abs(x).max())
    def band(hz, what):
        sos = signal.butter(3, hz, btype=what, fs=RATE, output='sos')
        return signal.sosfiltfilt(sos, x)
    low = band(230, 'lowpass')
    analytic = signal.hilbert(np.pad(low, (512,512)))[512:-512]
    phase = np.unwrap(np.angle(analytic))
    speed = np.gradient(gaussian_filter1d(phase, 20)) * RATE/(2*np.pi)
    good = (speed>27)&(speed<360)&(abs(analytic)>max(.004,.045*abs(analytic).max()))
    by_sample = np.arange(len(x))
    if good.sum() > 5:
        hz = np.interp(by_sample,by_sample[good],speed[good])
    else:
        hz = np.full(len(x),50.)
    hz = np.clip(gaussian_filter1d(median_filter(hz, 15), 21),28,330)
    integrated = np.cumsum(hz)*2*np.pi/RATE
    mid = band([330,2500],'bandpass')
    high = band(2500,'highpass')
    times = (np.arange(FRAMES)/(FRAMES-1))**2
    frames = []
    for t in times:
        pos = min(len(x)-1,round(t*(len(x)-1)))
        pitch = hz[pos]
        half = int(np.clip(RATE/pitch*.83,56,510))
        ix = np.arange(max(0,pos-half),min(len(x),pos+half+1))
        weight = .5+.5*np.cos((ix-pos)*np.pi/(half+1))
        weight /= weight.sum()
        harmonics = min(36,int(6200/max(28,pitch)))
        # Estimate Fourier amplitudes along the fitted pitch sweep, then remove absolute phase.
        basis = np.exp(-1j*integrated[ix])
        power = basis.copy()
        coefficients = np.zeros(SIZE//2+1, dtype=complex)
        target = weight * (x[ix]-np.sum(weight*x[ix]))
        for harmonic in range(1,harmonics+1):
            coefficients[harmonic] = target@power
            power *= basis
        turn = np.angle(coefficients[1])+np.pi/2
        coefficients *= np.exp(-1j*turn*np.arange(len(coefficients)))
        wave = np.fft.irfft(coefficients, n=SIZE)*SIZE
        rms = np.sqrt(np.mean(wave**2))
        if rms < .007:
            wave = np.sin(2*np.pi*np.arange(SIZE)/SIZE)
        else:
            wave /= rms*np.sqrt(2)
        wave = np.clip(wave,-2.8,2.8)
        # A tighter detector lets short noise attacks survive the longer pitch-analysis window.
        half_env = int(np.interp(pos, [0,RATE*.04], [22,102]))
        part = slice(max(0,pos-half_env),min(len(x),pos+half_env+1))
        energy = lambda y: np.sqrt(np.mean(y[part]**2))
        frames.append(struct.pack('<4f',pitch,energy(x),energy(mid),energy(high))+
                      np.rint(wave*11000).astype('<i2').tobytes())
    return struct.pack('<f',len(x)/RATE)+b''.join(frames)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bank'); parser.add_argument('output')
    args=parser.parse_args()
    with zipfile.ZipFile(args.bank) as z, open(args.output,'wb') as out:
        rows=list(csv.reader(io.StringIO(z.read('catalog.tsv').decode()),delimiter='\t'))
        out.write(b'PKHS'+struct.pack('<III',len(rows),FRAMES,SIZE))
        for i,row in enumerate(rows):
            with warnings.catch_warnings():
                warnings.simplefilter('ignore');rate,x=wavfile.read(io.BytesIO(z.read(row[4])))
            out.write(measure(x,rate))
            if i%250==0: print(i,'/',len(rows),flush=True)
if __name__=='__main__': main()
