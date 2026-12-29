#include "reed.h"
P mk(double f,double Ls,double xr,double a,double e,double p0){P q;q.f1=f;q.L=.040*std::pow(f/130,-.45)*Ls;q.W=std::min(q.L*.25,.0127);double t=f*q.L*q.L/565;
 q.M=.64*8490*q.L*q.W*t;q.a=a;q.x0=xr*q.L;q.Kp=2.6;q.Sc=2.5e-4;q.p0=p0;q.e=e;return q;}
int main(){
 puts("benchmark reed (Adachi's, clearance .05, 2mm plate, 1 kPa): jet = dj*0.5sqrt(S/pi)+lam ; target 26-40 cycles, -2.5 Hz/kPa");
 for(auto [dj,l]:{std::pair{2.,0.},{1.,.3e-3},{1.,.5e-3},{1.,.8e-3},{1.,1.2e-3},{1.,2e-3}}){P p;p.dj=dj;p.lam=l;A r=analyse(p,fast(p,2,192e3,1),192e3);P q=p;q.p0=300;q.p0=400;A s=analyse(q,fast(q,3,192e3,1),192e3);
  printf("dj %.0f lam %.1fmm: attack %.0f cycles, swing %.2f mm, slope %.2f Hz/kPa, h2 %.1f h3 %.1f\n",dj,l*1e3,r.att*r.f,r.amp*1e3,(r.f-s.f)/.6,20*log10(r.h[2]/r.h[1]),20*log10(r.h[3]/r.h[1]));}
 puts("compass grid at 600 Pa, 0.5-2 mm plates: how many voicings speak in 10-45 cycles");
 for(double l:{0.,.5e-3,1e-3})for(int m=29;m<=101;m+=12){double f=440*std::pow(2,(m-69)/12.);int n=0,s=0,g=0;double bd=1e9;P bp;A br;
  for(double e:{.5e-3,2e-3})for(double Ls:{.5,.6,.7,.8,1.,1.2,1.35})for(double xr:{.005,.01,.02,.03,.045,.06})for(double a:{.02e-3,.03e-3,.05e-3,.08e-3,.12e-3}){
   P q=mk(f,Ls,xr,a,e,600);if(q.L>.095)continue;q.lam=l;q.dj=l>0?1:2;double fs=f>1000?192e3:96e3;A r=analyse(q,fast(q,std::max(1.0,60/f),fs,1),fs);n++;if(std::isnan(r.f))continue;s++;double cy=r.att*r.f;
   if(cy>=10&&cy<=45)g++;double d=std::fabs(std::log(cy/25));if(d<bd){bd=d;bp=q;br=r;}}
  printf("lam %.1f m%-3d sounding %3d/%d good %3d ",l*1e3,m,s,n,g);if(s){printf("L %.1f t %.2f x0 %.2f a %.2f e %.1f ",bp.L*1e3,bp.f1*bp.L*bp.L/565*1e3,bp.x0*1e3,bp.a*1e3,bp.e*1e3);pr("",bp,br);}else puts("");}
 puts("KB's own refit (thick plate, jet x3, Cd 4), width x2");
 for(double k:{1.,.39})for(double w:{1.,2.}){P q;q.e=1;q.dj=3;q.Cd=4;q.W*=w;q.M*=w;auto o=fast(q,1.5,192e3,1);A r=analyse(q,o,192e3,k);double c=0,d=0;for(int h=1;h<=10;h++){c+=h*r.h[h]*r.h[h];d+=r.h[h]*r.h[h];}printf("swept-air weight %.2f width x%g level %.1f dB brightness %.2f\n",k,w,r.lev,c/d);}
}
