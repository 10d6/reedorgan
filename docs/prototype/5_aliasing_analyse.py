import numpy as np,glob,sys
for n in sorted(glob.glob(sys.argv[1]+'/al_*.bin')):
    p=n.rsplit('/',1)[1][3:-4].split('_');fs=abs(float(p[1]))*1e3
    x=np.fromfile(n);x=x[len(x)//3:];N=len(x);w=np.blackman(N);X=np.abs(np.fft.rfft((x-x.mean())*w));fr=np.arange(len(X))*fs/N;X*=fr
    k=np.argmax(np.abs(np.fft.rfft((x-x.mean())*w))*(fr<1.3*float(p[0]))*(fr>.7*float(p[0])));f0=fr[k]
    # refine f0 with a high harmonic-free parabola
    Y=np.log(np.abs(np.fft.rfft((x-x.mean())*w))[k-1:k+2]);f0+=.5*(Y[0]-Y[2])/(Y[0]-2*Y[1]+Y[2])*fs/N
    b=(fr>100)&(fr<16000);h=np.abs(fr/f0-np.round(fr/f0))*f0<6
    print(p[0],'int rate %.0f'%(fs/1e3*(8 if float(p[1])<0 else 1)),'f0 %.2f'%f0,'inharmonic/total below 16k: %.1f dB'%(10*np.log10((X[b&~h]**2).sum()/(X[b]**2).sum())))
