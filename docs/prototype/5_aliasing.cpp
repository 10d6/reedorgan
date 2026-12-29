#include "reed.h"
// steady output dQ/dt at several internal rates, for an aliasing check
int main(){for(double f:{264.,880.})for(double fs:{48e3,96e3,192e3,384e3,3072e3}){P q;q.f1=f;q.L=.040*std::pow(f/130,-.45)*.7;q.W=q.L*.25;q.M=.64*8490*q.L*q.W*(f*q.L*q.L/565);q.a=.03e-3;q.x0=.01*q.L;q.Kp=2.6;q.Sc=2.5e-4;q.p0=600;q.e=2e-3;
 int dec=fs>2e6?8:1;auto o=fast(q,3,fs,dec);char n[64];snprintf(n,64,"al_%g_%g.bin",f,fs/dec/1e3*(dec>1?-1:1));FILE*g=fopen(n,"wb");for(size_t i=0;i<o.x.size();i++){double v=o.U[i]-.39*q.L*q.W*o.v[i];fwrite(&v,8,1,g);}fclose(g);}}
