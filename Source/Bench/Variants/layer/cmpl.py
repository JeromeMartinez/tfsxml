# cmpl.py "C CPP L SIMD L:-Dx ..." rounds places: speed, the place of all the functions is random (mean of the places, best of the rounds)
import sys,os,subprocess,re,random
from concurrent.futures import ThreadPoolExecutor
vs=sys.argv[1].split(); R=int(sys.argv[2]); K=int(sys.argv[3]); N=os.cpu_count() or 4
CXX=os.environ.get('CXX','g++'); CC=os.environ.get('CC','gcc'); CF=os.environ.get('CF','').split()
H='Variants/layer/'; D=H+'bin/'; os.makedirs(D,exist_ok=True); O=H+'others'; T='../tfsjson/'
def sh(c): subprocess.check_call(c)
if not os.path.exists(O+'/simdjson.o'):
    os.makedirs(O+'/simdjson',exist_ok=True); g=['git','-C',O+'/simdjson']
    sh(g+['init','-q']); sh(g+['fetch','-q','--depth','1','https://github.com/simdjson/simdjson.git','f86c0e38c6b677358bff7b4dab69ee5b23d6d11e']); sh(g+['-c','advice.detachedHead=false','checkout','-q','FETCH_HEAD'])
    sh([CXX,'-std=c++17','-O2','-c',O+'/simdjson/singleheader/simdjson.cpp','-o',O+'/simdjson.o'])
def pad(a,b,seed):
    s=open(a).read(); rnd=random.Random(seed); n=[0]
    def f(m): n[0]+=1; return m.group(0)+'\t.skip %d, 0\n'%(16*rnd.randint(0,3))
    s=re.sub(r'^\t\.section\t\.text\.[^\n]*\n',f,s,flags=re.M); open(b,'w').write(s); assert n[0]>3,(a,n[0])
pool=ThreadPoolExecutor(N)
sh([CC,'-O2','-ffunction-sections']+CF+['-I..','-S',T+'tfsjson.c','-o',D+'tfsjson.s'])
def c_part(k):
    pad(D+'tfsjson.s',D+'t%d.s'%k,k); sh([CC,'-c',D+'t%d.s'%k,'-o',D+'tfsjson.%d.o'%k])
list(pool.map(c_part,range(K)))
def build(i):
    n,*fl=vs[i].split(':'); fl=fl[0].split(',') if fl else []
    lib={'C':'0','CPP':'1'}.get(n,'11'); inc=[]; objs=[]; cpp=None
    if n=='SIMD': inc=['-I'+O]; objs=[O+'/simdjson.o']
    elif n not in('C','CPP'):
        e='%sinc%d/simdjson/singleheader'%(D,i); os.makedirs(e,exist_ok=True); d=T if n=='L' else H+n+'/'
        open(e+'/simdjson.h','w').write('#include "%s/tfsjson_simdjson.h"\n'%os.path.abspath(d)); inc=['-I%sinc%d'%(D,i)]; cpp=d+'tfsjson_simdjson.cpp'
        sh([CXX,'-std=c++17','-O2','-ffunction-sections']+CF+fl+['-I'+T,'-I..','-S',cpp,'-o','%sl%d.s'%(D,i)])
    sh([CXX,'-std=c++17','-O2','-ffunction-sections']+CF+fl+['-DLIBRARY='+lib,'-Dlib=lib'+lib,'-DFORMAT="json.h"','-DNDEBUG']+inc+['-I.','-I'+T,'-I..','-S',H+'quick.cpp','-o','%sq%d.s'%(D,i)])
    for k in range(K):
        o=[]
        for a in ['q']+(['l'] if cpp else []):
            f='%s%s%d.%d'%(D,a,i,k); pad('%s%s%d.s'%(D,a,i),f+'.s',1000+k); sh([CXX,'-c',f+'.s','-o',f+'.o']); o.append(f+'.o')
        sh([CXX]+o+objs+[D+'tfsjson.%d.o'%k,'-Wl,--gc-sections','-o','%sb%d.%d'%(D,i,k)])
list(pool.map(build,range(len(vs))))
best={}; turn=0
for r in range(R):
    for k in range(K):
        o=list(range(len(vs))); o=o[turn%len(vs):]+o[:turn%len(vs)]; turn+=1
        for i in o:
            p=subprocess.run(['%sb%d.%d'%(D,i,k),str(r%2)],capture_output=True,text=True)
            if p.returncode: print('REF',vs[i],p.stderr.strip())
            for j,x in enumerate(float(y) for y in p.stdout.rstrip().split('\t')[1:]):
                if x>best.get((i,k,j),0): best[(i,k,j)]=x
base=vs.index('SIMD') if 'SIMD' in vs else 0
print('REF %-12s'%'json'+''.join('%15s'%c for c in ('1Ko','100Ko','10Mo','longs','nombres','petits','find')))
for i,v in enumerate(vs):
    l='REF %-12s'%v[:12]
    for j in range(7):
        m=sum(best.get((i,k,j),0) for k in range(K))/K; b=sum(best.get((base,k,j),0) for k in range(K))/K
        l+=' %6.0f (%+5.1f)'%(m,100*(m/b-1) if b else 0)
    print(l)
