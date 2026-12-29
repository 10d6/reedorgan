#include "reed.h"
int main(){
 {P p;p.a=.14e-3;p.e=1;p.dj=1;p.Cd=0;pr("Adachi ref 500k",p,analyse(p,ref(p,4,5e5,5),1e5));}
 P p;puts("-- refit reed, 1 kPa");pr("RK4 1M",p,analyse(p,ref(p,1.5,1e6,10),1e5));
 for(double fs:{48e3,96e3,192e3,384e3}){char b[40];snprintf(b,40,"closed-form %gk",fs/1e3);pr(b,p,analyse(p,fast(p,1.5,fs,1),fs));}
 puts("-- compass, KB scale (L law, W=L/4 capped .5in, M=.64 m, a .05->.15, x0 .01L, K=2.6 on 2.5cm2, 600 Pa), RK4 1M vs closed form 192k / 96k");
 for(double e:{2e-3,.5e-3}){printf("plate %.1f mm\n",e*1e3);
 for(int m=29;m<=101;m+=12)for(int c=0;c<3;c++){double f=440*std::pow(2,(m-69)/12.);P q;q.f1=f;q.L=.040*std::pow(f/130,-.45);if(f<65)q.L=std::min(q.L*1.2,.089);q.W=std::min(q.L*.25,.0127);double t=f*q.L*q.L/565;
  q.M=.64*8490*q.L*q.W*t;q.a=1e-3*std::clamp(.05*std::pow(f/265,-.785),.03,.18);q.x0=.01*q.L;q.Kp=2.6;q.Sc=2.5e-4;q.p0=600;q.e=e;
  double fs=c==0?1e6:c==1?192e3:96e3;char b[40];snprintf(b,40,"m%d %s",m,c==0?"RK4":c==1?"192k":"96k");double d=std::max(1.2,60/f);
  pr(b,q,analyse(q,c==0?ref(q,d,fs,5):fast(q,d,fs,1),c==0?fs/5:fs));}}
}
