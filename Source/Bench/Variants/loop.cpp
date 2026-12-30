/* loop kind(-1 mixed,0 long,1 values,2 small,-2 find) size ms : lit en boucle, affiche Mo/s (meilleur de tranches) */
#include FORMAT
#include <chrono>
int main(int c,char**v){int k=atoi(v[1]);size_t z=strtoul(v[2],0,10);double ms=atof(v[3]);sink a,b;std::string d=k<0?generate(z,a,b):generate_other(k,z,a);size_t n=d.size();size_t st=(n+127)/64*64;size_t cnt=std::max<size_t>(1,200000/n);std::vector<char> B(cnt*st);double best=0,tot=0;sink s;
 while(tot<ms){for(size_t i=0;i<cnt;i++){memcpy(&B[i*st],d.data(),n);memset(&B[i*st+n],0,st-n);}auto t=std::chrono::steady_clock::now();int R=1;for(int r=0;r<R;r++)for(size_t i=0;i<cnt;i++){content C={&B[i*st],n};if(k==-2)Libraries[0]->Find(C,s);else Libraries[0]->Read(C,s);}double e=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();tot+=e;best=std::max(best,n*cnt*R/e/1000);}
 fprintf(stderr,"%.0f\n",best);volatile uint64_t q=s.Sum;(void)q;return 0;}
