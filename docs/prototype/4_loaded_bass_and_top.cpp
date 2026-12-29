#include "reed.h"
int main(){puts("bass: tongue mass (and stiffness) x loading, jet = 0.5sqrt(S/pi)+0.7 mm, 600 Pa; good = attack < 350 ms, within 40 cents, swing > 1.5 mm");
 for(int m:{17,24,29,36,41})for(double ld:{1.,2.,3.,4.}){double f=440*std::pow(2,(m-69)/12.);int n=0,s=0,g=0;double bd=1e9;P bp;A br;
  for(double L:{.06,.075,.089,.1})for(double e:{.5e-3,1e-3,2e-3})for(double x:{.5e-3,1e-3,1.5e-3,2.5e-3,4e-3})for(double a:{.05e-3,.1e-3,.15e-3}){P q;q.f1=f;q.L=L;q.W=.0127;
   q.M=.64*8490*q.L*q.W*(f*L*L/565)*ld;q.a=a;q.x0=x;q.e=e;q.dj=1;q.lam=.7e-3;q.Kp=2.6;q.Sc=2.5e-4;q.p0=600;
   A r=analyse(q,fast(q,2.5,48e3,1),48e3);n++;if(std::isnan(r.f))continue;s++;bool ok=r.att<.35&&r.att*r.f>2&&std::fabs(r.cents)<40&&r.amp>1.5e-3;if(ok){g++;double d=std::fabs(r.cents);if(d<bd){bd=d;bp=q;br=r;}}}
  printf("m%-3d load x%.0f sounding %3d/%d good %3d ",m,ld,s,n,g);if(g){printf("L %.0f M %.1fg x0 %.1f a %.2f e %.1f ",bp.L*1e3,bp.M*1e3,bp.x0*1e3,bp.a*1e3,bp.e*1e3);pr("",bp,br);}else puts("");}
 puts("top, with plate term .7mm: count attack < 60 ms and swing > 0.3 mm");
 for(int m:{77,84,89,96,101}){double f=440*std::pow(2,(m-69)/12.);int n=0,g=0;for(double L:{.005,.006,.007,.008,.010,.012})for(double x:{.05e-3,.1e-3,.2e-3,.3e-3})for(double a:{.02e-3,.03e-3,.05e-3})for(double p0:{600.}){P q;q.f1=f;q.L=L;q.W=L/4;q.M=.64*8490*L*q.W*(f*L*L/565);q.a=a;q.x0=x;q.e=1e-3;q.dj=1;q.lam=.7e-3;q.Kp=2.6;q.Sc=2.5e-4;q.p0=p0;A r=analyse(q,fast(q,.8,192e3,1),192e3);n++;if(r.att<.06&&r.amp>.3e-3)g++;}
  printf("m%d good %d/%d\n",m,g,n);}
}
