// Loops left as soon as something is found, whose bound may be far past what can be read:
// the last of what is there ends where a page does, and the next page cannot be read.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#define N 400
#define F __attribute__((noinline))
float a[N]; double d[N]; int x[N]; unsigned char c[N]; short h[N]; int y[N];
F int s1(float t){ int j=-2; float v=-1; for(int i=0;i<N;i++) if(a[i]>t){ j=i; v=a[i]; goto o; } o: return (int)(v*3)+j; }
F int s2(double t){ for(int i=0;i<N;i++) if(d[i]>t) return i; return -1; }
F int s3(int *p,int n,int k){ for(int i=0;i<n;i++) if(p[i]==k) return i; return -1; }
F int s4(unsigned char *p,int n,int k){ int i; for(i=0;i<n;i++) if(p[i]==k||p[i]==0) break; return i; }
F int s5(short *p,long n,int k){ for(long i=0;i<n;i++){ if(p[i]==k) return i; if(p[i]==k+1) return -i; } return 99999; }
F int s6(int *p,int *q,int n){ for(int i=0;i<n;i++) if(p[i]!=q[i]) return i; return -1; }
F int s7(void){ for(int i=0;i<N;i++) if(x[i]!=y[i]) return i; return -1; }
F int s8(int k){ for(int i=N-1;i>=0;i--) if(x[i]==k) return i; return -1; }
F int s9(int *p,int n){ for(int i=0;i<n;i++) if(p[i]!=i) return i; return -1; }
F int *s10(int *p,int *e,int *k){ while(p!=e && *p!=*k) p++; return p; }
F int s11(int k){ for(int i=0;i<N;i++){ if(x[i]==k) return i; if(y[i]==k) return i+1000; } return -1; }
F int s12(unsigned char *p,int n,int k){ int s=0; for(int i=0;i<n;i++){ if(p[i]==k) return s; s+=2; } return s+1; }
F unsigned s13(unsigned *p,unsigned n,unsigned k){ unsigned i=0; while(i<n && p[i]<k) i++; return i; }
int main(void){ unsigned r=1; long pg=sysconf(_SC_PAGESIZE);
 char *m=mmap(0,3*pg,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0); mprotect(m+2*pg,pg,PROT_NONE); char *end=m+2*pg;
 for(int t=0;t<3000;t++){ r=r*1103515245+12345; int at=(r>>16)%N; int k=(t%50)+1;
  memset(a,0,sizeof a); memset(d,0,sizeof d); for(int i=0;i<N;i++){ x[i]=y[i]=1000+i; }
  if(t%7){ a[at]=k+.5f; a[(at+9)%N]=k+1; d[at]=k+2; x[at]=k; y[(at*3)%N]=k; }
  printf("%d %d %d %d %d ",t,s1(k),s2(k),s7(),s8(k)); printf("%d ",s11(k));
  r=r*1103515245+12345; int n=(r>>16)%300, off=(r>>9)&3, w=n? (r>>20)%(n*5/4+1):0;
  int *p=(int*)end-n-((t&1)?off:0); for(int i=0;i<n;i++) p[i]=i; if(w<n) p[w]=-7;
  int kk=-7; printf("%d %d %ld %u %d ",s3(p,w<n&&(t&2)?100000000:n,-7),s9(p,w<n&&(t&2)?100000000:n),(long)(s10(p,p+n,&kk)-p),s13((unsigned*)p,n,500),s6(p,x,n<N?n:N));
  unsigned char *q=(unsigned char*)end-n-((t&1)?off:0); for(int i=0;i<n;i++) q[i]=i%100+2; if(w<n) q[w]=t&4?0:200;
  printf("%d %d ",s4(q,w<n&&(t&2)?100000000:n,200),s12(q,n,200));
  short *g=(short*)end-n-((t&1)?off:0); for(int i=0;i<n;i++) g[i]=i; if(w<n) g[w]=-7; if(n>3) g[n/2]=-6;
  printf("%d\n",s5(g,n,-7)); } }
