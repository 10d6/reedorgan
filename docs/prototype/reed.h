#pragma once
#include <cmath>
#include <vector>
#include <cstdio>
#include <algorithm>
constexpr double RHO=1.17, PI=3.14159265358979323846;
struct P{double f1=267.6,zeta=.003,L=32.8e-3,W=3.45e-3,a=.05e-3,x0=.3e-3,M=1.6533e-4,Sc=14.8e-3*14.6e-3,Kp=35,Kr=8,p0=1000,e=2e-3,dj=2,Cd=1,topen=.005,lam=0;};
inline double area(const P&p,double x){double g=x>0?x:(x>=-p.e?0:x+p.e);return (p.L+p.W)*std::sqrt(g*g+p.a*p.a);}
struct Out{std::vector<double>x,U,v;};
// reference: RK4, as free_reed_modal.py shape=rigid
inline Out ref(const P&p,double dur,double fs,int dec){
  double w=2*PI*p.f1,dt=1/fs;double s[3]={0,0,0};Out o;long n=dur*fs;
  auto f=[&](double t,const double*s,double*d){double S=area(p,p.x0+s[0]);double jl=p.dj*.5*std::sqrt(S/PI)+p.lam;
    double r=std::min(std::max(t/p.topen,.02),1.);double q=.5*RHO*s[2]*std::fabs(s[2]);double pr=p.Kr*q/(S*S);
    double pu=p.p0-p.Kp/(r*r)*q/(p.Sc*p.Sc);d[0]=s[1];d[1]=-w*w*s[0]-2*p.zeta*w*s[1]-pr*p.W*p.L/p.M-.5*RHO*p.Cd*p.W*p.L*std::fabs(s[1])*s[1]/p.M;
    d[2]=(pu-pr)*S/(RHO*jl);};
  for(long i=0;i<n;i++){double t=i*dt;if(i%dec==0){o.x.push_back(p.x0+s[0]);o.U.push_back(s[2]);o.v.push_back(s[1]);}
    double k1[3],k2[3],k3[3],k4[3],q[3];f(t,s,k1);for(int j=0;j<3;j++)q[j]=s[j]+dt/2*k1[j];f(t+dt/2,q,k2);for(int j=0;j<3;j++)q[j]=s[j]+dt/2*k2[j];f(t+dt/2,q,k3);
    for(int j=0;j<3;j++)q[j]=s[j]+dt*k3[j];f(t+dt,q,k4);for(int j=0;j<3;j++)s[j]+=dt/6*(k1[j]+2*k2[j]+2*k3[j]+k4[j]);}
  return o;}
// cheap: flow solved implicitly in closed form (quadratic), tongue by the exact rotation of its own mode + kick
inline Out fast(const P&p,double dur,double fs,int dec){
  double w=2*PI*p.f1,dt=1/fs,wd=w*std::sqrt(1-p.zeta*p.zeta),E=std::exp(-p.zeta*w*dt),c=std::cos(wd*dt),sn=std::sin(wd*dt);
  double zz=p.zeta*w/wd;double A11=E*(c+zz*sn),A12=E*sn/wd,A21=-E*w*w/wd*sn,A22=E*(c-zz*sn);
  double x=0,v=0,U=0;Out o;long n=dur*fs;
  for(long i=0;i<n;i++){if(i%dec==0){o.x.push_back(p.x0+x);o.U.push_back(U);o.v.push_back(v);}
    double t=(i+.5)*dt;double S=area(p,p.x0+x+.5*dt*v);double jl=p.dj*.5*std::sqrt(S/PI)+p.lam;double r=std::min(std::max(t/p.topen,.02),1.);
    double A=RHO*jl/(S*dt),B=.5*RHO*(p.Kr/(S*S)+p.Kp/(r*r*p.Sc*p.Sc));
    // implicit midpoint-like: Um=(U+U1)/2 ; A*2*(Um-U)=p0-B*Um^2
    double A2=2*A;double Um=(-A2+std::sqrt(A2*A2+4*B*(p.p0+A2*U)))/(2*B);double U1=2*Um-U;if(U1<0)U1=0;
    double Ua=.5*(U+U1);double pr=p.Kr*.5*RHO*Ua*Ua/(S*S);
    double acc=-pr*p.W*p.L/p.M-.5*RHO*p.Cd*p.W*p.L*std::fabs(v)*v/p.M;
    v+=.5*dt*acc;double nx=A11*x+A12*v,nv=A21*x+A22*v;x=nx;v=nv+.5*dt*acc;U=U1;}
  return o;}
struct A{double f=NAN,cents=NAN,amp=NAN,att=NAN,h[11]={},lev=NAN;};
inline A analyse(const P&p,const Out&o,double fs,double k=.39){A r;size_t n=o.x.size(),n0=n*3/4;double mean=0,mx=-1e9,mn=1e9;
  for(size_t i=n0;i<n;i++){mean+=o.x[i];mx=std::max(mx,o.x[i]);mn=std::min(mn,o.x[i]);}mean/=n-n0;r.amp=(mx-mn)/2;if(r.amp<2e-5||!(r.amp<1))return r;
  double t0=-1,t1=-1;int c=0;for(size_t i=n0+1;i<n;i++)if(o.x[i-1]<mean&&o.x[i]>=mean){double t=i-1+(mean-o.x[i-1])/(o.x[i]-o.x[i-1]);if(t0<0)t0=t;else c++;t1=t;}
  if(c<2)return r;r.f=c*fs/(t1-t0);r.cents=1200*std::log2(r.f/p.f1);
  auto Q=[&](size_t i){return o.U[i]-k*p.L*p.W*o.v[i];};
  size_t a=std::ceil(t0),b=std::floor(t1);for(int h=1;h<=10;h++){double re=0,im=0;for(size_t i=a;i<b;i++){double ph=2*PI*h*r.f*i/fs;re+=Q(i)*std::cos(ph);im+=Q(i)*std::sin(ph);}r.h[h]=2*std::hypot(re,im)/(b-a)*2*PI*h*r.f*RHO;}
  double pw=0;for(int h=1;h<=10;h++)pw+=r.h[h]*r.h[h];r.lev=10*std::log10(pw);
  size_t per=std::lround(fs/r.f);double fin=r.h[1];for(size_t j=0;(j+1)*per<n;j++){double re=0,im=0;for(size_t i=j*per;i<(j+1)*per;i++){double ph=2*PI*r.f*i/fs;re+=Q(i)*std::cos(ph);im+=Q(i)*std::sin(ph);}
    if(2*std::hypot(re,im)/per*2*PI*r.f*RHO>=fin*.5623){r.att=(j+1)*per/fs;break;}}
  return r;}
inline void pr(const char*t,const P&p,const A&r){std::printf("%-22s f0 %7.1f f %8.2f (%+6.1fc) swing %5.2fmm (%4.1f%%L) att %5.0fms %4.0fcy lev %5.1f |",t,p.f1,r.f,r.cents,r.amp*1e3,100*r.amp/p.L,r.att*1e3,r.att*r.f,r.lev);for(int h=2;h<=8;h++)std::printf(" %5.1f",20*std::log10(r.h[h]/r.h[1]));puts("");}
