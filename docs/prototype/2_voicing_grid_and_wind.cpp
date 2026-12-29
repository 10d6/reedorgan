#include "reed.h"
P mk(double f,double Ls,double xr,double a,double e,double p0,double z=.003){P q;q.f1=f;q.L=.040*std::pow(f/130,-.45)*Ls;q.W=std::min(q.L*.25,.0127);double t=f*q.L*q.L/565;
 q.M=.64*8490*q.L*q.W*t;q.a=a;q.x0=xr*q.L;q.Kp=2.6;q.Sc=2.5e-4;q.p0=p0;q.e=e;q.zeta=z;return q;}
int main(){
 puts("grid: L scale x set/L x clearance; counts sounding, count with attack 10-45 cycles, and the best (nearest 28 cycles)");
 for(double e:{2e-3,.5e-3})for(int m=29;m<=101;m+=12){double f=440*std::pow(2,(m-69)/12.);int n=0,s=0,g=0;double bd=1e9;P bp;A br;
  for(double Ls:{.5,.6,.7,.8,1.,1.2})for(double xr:{.005,.01,.02,.03,.045})for(double a:{.02e-3,.03e-3,.05e-3,.08e-3,.12e-3}){
   P q=mk(f,Ls,xr,a,e,600);double fs=f>1000?192e3:96e3;A r=analyse(q,fast(q,std::max(1.2,60/f),fs,1),fs);n++;if(std::isnan(r.f))continue;s++;double cy=r.att*r.f;
   if(cy>=10&&cy<=45)g++;double d=std::fabs(std::log(cy/28));if(d<bd){bd=d;bp=q;br=r;}}
  printf("e %.1f m%-3d sounding %3d/%d good %3d ",e*1e3,m,s,n,g);if(s){printf("L %.1f W %.1f t %.2f x0 %.2f a %.2f mm ",bp.L*1e3,bp.W*1e3,bp.f1*bp.L*bp.L/565*1e3,bp.x0*1e3,bp.a*1e3);pr("",bp,br);}else puts("");}
 puts("wind sweep on a C4 reed that speaks (L*.8,x0 .01L,a .05, e .5)");
 for(double p0:{100.,200.,300.,450.,600.,750.,900.,1200.}){P q=mk(261.6,.8,.01,.05e-3,.5e-3,p0);char b[20];snprintf(b,20,"%g Pa",p0);pr(b,q,analyse(q,fast(q,2,96e3,1),96e3));}
 puts("swept-air weight on width x2 (refit reed 2mm): kappa 1 (as the rigid code) vs 0.39");
 for(double k:{1.,.39})for(double w:{1.,2.}){P q;q.W*=w;q.M*=w;auto o=fast(q,1.5,192e3,1);A r=analyse(q,o,192e3,k);double c=0,d=0;for(int h=1;h<=10;h++){c+=h*r.h[h]*r.h[h];d+=r.h[h]*r.h[h];}printf("kappa %.2f width x%g level %.1f dB centroid %.2f\n",k,w,r.lev,c/d);}
}
