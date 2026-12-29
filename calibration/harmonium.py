"""Each note of the CC0 harmonium recording (donyaquick, Freesound 330410): is it a real free reed,
and how fast does it speak? Follows the fundamental of the lower of its two sets, the only partial
that set has to itself. Also takes our own render of the same kind of notes (--ours spacing_s count).

    python3 calibration/harmonium.py <330410....wav>          writes harmonium_330410.csv here
    python3 calibration/harmonium.py <render.wav> --ours 2.5 16
"""
import sys
import numpy as np,soundfile as sf
from scipy.signal import oaconvolve
F=sys.argv[1]
x,fs=sf.read(F);m=x.mean(1)
B=[(0,10.8),(10.9,22.2),(22.5,31.2),(31.4,39.9),(40.1,50.2),(51.2,61.7),(61.9,71.2),(71.3,80.5),(80.6,88.5),(88.5,99.3),(99.3,108.4),(108.4,116.3),(116.4,125),(125,128.7),(128.7,136.7),(136.7,144.1),(144.1,153.1),(153.1,161),(161,169),(169,179.1),(179.1,189.4),(189.4,200.1),(200.1,209.2),(209.2,219.2),(219.2,228.3),(228.3,239.4),(239.4,249.1),(249.1,259.6),(259.6,270.1),(270.1,280),(280,291.4),(291.4,301.6),(301.6,311.4),(311.4,318.6),(318.6,328.8),(328.8,337.3),(337.3,346.6),(346.6,355),(355,363.8),(363.8,373.6)]
if '--ours' in sys.argv:
    i=sys.argv.index('--ours');d=float(sys.argv[i+1]);B=[(k*d,k*d+d) for k in range(int(sys.argv[i+2]))]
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
