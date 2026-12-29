// N reeds in lanes of 4 (float), closed-form flow; time per reed-second at 96k and 192k
#include <cmath>
#include <cstdio>
#include <chrono>
typedef float v4 __attribute__((vector_size(16)));
#ifdef __wasm__
#include <wasm_simd128.h>
static inline v4 sq(v4 a){return (v4)wasm_f32x4_sqrt((v128_t)a);}
static inline v4 mx(v4 a,v4 b){return (v4)wasm_f32x4_max((v128_t)a,(v128_t)b);}
#else
#include <xmmintrin.h>
static inline v4 sq(v4 a){return _mm_sqrt_ps(a);}
static inline v4 mx(v4 a,v4 b){return _mm_max_ps(a,b);}
#endif
struct G{v4 x,v,U,x0,a2,e,per,A11,A12,A21,A22,kF,kD,B0,jl,slw;};
int main(){constexpr int NG=32;static G g[NG];v4 z{};
 for(int i=0;i<NG;i++){float f=100+i*20.f,dt=1/192000.f,w=6.2832f*f;auto s=[](float q){return v4{q,q,q,q};};G&r=g[i];float L=.03f,W=.0075f,M=.64f*8490*L*W*.0003f;
  r.x=r.v=r.U=z;r.x0=s(.3f);/*mm*/r.a2=s(.0025f);r.e=s(.5f);r.per=s((L+W)*1e3f);/*mm2*/
  float c=cosf(w*dt),sn=sinf(w*dt),E=expf(-.003f*w*dt);r.A11=s(E*c);r.A12=s(E*sn/w);r.A21=s(-E*sn*w);r.A22=s(E*c);
  r.kF=s(-8*.585f*W*L/M*1e3f*.5f*dt);r.kD=s(-.585f*W*L/M*1e-3f*.5f*dt);r.B0=s(.585f*2.6f/(250.f*250.f)*1.f);r.jl=s(2*.5f/1.7725f*1e-3f*1.17f*2/dt);r.slw=s(.39f*L*W);}
 // units: x mm, S mm2, U in m/s*mm2
 const v4 half{.5f,.5f,.5f,.5f},p0{600,600,600,600},two=half*4,four=two*2;int n=192000;v4 acc=z;const v4 dt2{.5f/192000,.5f/192000,.5f/192000,.5f/192000};
 auto t0=std::chrono::steady_clock::now();
 for(int i=0;i<n;i++)for(int k=0;k<NG;k++){G&r=g[k];v4 xm=r.x0+r.x+dt2*r.v;v4 gg=mx(xm,z)+mx(-xm-r.e,z);v4 S=r.per*sq(gg*gg+r.a2);
   v4 iS=1.f/S;v4 A=r.jl*sq(S)*iS;v4 B=4.68f*iS*iS+r.B0;v4 Um=(sq(A*A+four*B*(p0+A*r.U))-A)/(two*B);v4 vj=Um*iS;
   v4 av=mx(r.v,-r.v);v4 ac=r.kF*vj*vj+r.kD*av*r.v;v4 v=r.v+ac;v4 nx=r.A11*r.x+r.A12*v;r.v=r.A21*r.x+r.A22*v+ac;r.x=nx;r.U=mx(two*Um-r.U,z);acc+=r.U-r.slw*r.v;}
 double t=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
 printf("%d reeds x 1 s at 192k: %.3f s -> %.0f reeds in real time at 192k, %.0f at 96k (one core) [%g %g]\n",NG*4,t,NG*4/t,2*NG*4/t,(double)acc[0],(double)g[5].x[0]);}
