"""Each note of the CC0 harmonium recording (donyaquick, Freesound 330410): is it a real free reed,
and how fast does it speak? Follows the fundamental of the lower of its two sets, the only partial
that set has to itself. Also takes our own render of the same kind of notes (--ours spacing_s count).

    python3 calibration/harmonium.py <330410....wav>          writes harmonium_330410.csv here
    python3 calibration/harmonium.py <render.wav> --ours 2.5 14
"""
import sys
import numpy as np
from scipy.signal import oaconvolve
from takes import load
m,fs,B=load()
def comp(s,fr,win):
    w=int(win*fs);k=np.hanning(w);k/=k.sum();return 2*oaconvolve(s*np.exp(-2j*np.pi*fr*np.arange(len(s))/fs),k,'same')
R=[]
for a,b in B:
    s=m[int(a*fs):int(b*fs)];mid=s[len(s)//4:3*len(s)//4];N=len(mid);X=np.abs(np.fft.rfft(mid*np.blackman(N),4*N));ff=np.arange(len(X))*fs/4/N
    # strongest low partial family: choose f0 in 90..620 with the best harmonic sum where odd harmonics exist
    L=np.log(X+1e-3);c=np.arange(90,620,.2);sc=sum(np.interp(c*k,ff,L) for k in (1,2,3,4,5));f0=c[sc.argmax()]
    i=(ff>f0*.985)&(ff<f0*1.015);f0=ff[i][X[i].argmax()]
    y=comp(s,f0,.25)[::int(.05*fs)];A=np.abs(y);fi=np.diff(np.unwrap(np.angle(y)))/(2*np.pi*.05);La=20*np.log10(A[:-1]+1e-9);ok=La>La.max()-9;ok[:14]=False;ok[-10:]=False
    cts=1200*np.log2(1+fi/f0);cc=np.corrcoef(La[ok],cts[ok])[0,1];sl=np.polyfit(La[ok],cts[ok],1)[0] if ok.sum()>3 else np.nan
    # attack on the lower fundamental: window 3 cycles
    e=np.abs(comp(s,f0,4/f0))[:int(2.5*fs)][::48];t=np.arange(len(e))*48/fs;fin=np.median(np.abs(comp(s,f0,.2))[int(1*fs):int(3*fs)]);d=20*np.log10(e/fin+1e-9)
    on=np.argmax(d>-5);
    j=on
    while j>0 and d[j]>-30:j-=1
    grow=np.nan
    lo=np.where(d[:on]<-25)[0];hi=np.where(d[:on]<-10)[0]
    if len(lo) and len(hi) and hi[-1]>lo[-1]: grow=(15/8.686)/((t[hi[-1]]-t[lo[-1]])*f0)
    ms=(t[on]-t[j])*1e3
    mi=69+12*np.log2(f0/440);R.append((mi,f0,cc,sl,(np.ptp(La[ok]) if ok.any() else np.nan),ms,ms*f0/1e3,grow))
    print('%6.1fs f %.2f midi %.2f | level span %4.1f dB, pitch-level corr %+.2f slope %+.2f c/dB | -30 to -5 dB %4.0f ms = %4.1f cycles, growth %.3f/cycle'%(a,f0,mi,(np.ptp(La[ok]) if ok.any() else np.nan),cc,sl,ms,ms*f0/1e3,grow))
R=np.array(R);print('medians: corr %.2f slope %.2f c/dB, rise %.0f ms, %.1f cycles, growth %.3f'%tuple(np.nanmedian(R[:,k]) for k in (2,3,5,6,7)));print('negative corr in %d of %d'%((R[:,2]<0).sum(),len(R)))
if '--ours' not in sys.argv: np.savetxt(__file__.replace('harmonium.py','harmonium_330410.csv'),R,delimiter=',',header='midi,f_hz,corr,cents_per_db,span_db,rise_ms,rise_cycles,growth_per_cycle',comments='',fmt='%.4g')
