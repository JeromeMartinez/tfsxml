#!/usr/bin/env python3
# cmpt.py xml|json LIB "nom=dossier nom=dossier..." tours places : compare des versions completes du depot (chacune avec ses entetes et son programme), places des fonctions tirees au hasard, ordre tournant
# LIB : 0 = C, 1 = C++, layer = couche tinyxml2 ou simdjson ; 1re version = reference
import sys,os,subprocess,re,random
from concurrent.futures import ThreadPoolExecutor
S=os.path.dirname(os.path.abspath(__file__)); X=S; O=S
f,lib=sys.argv[1],sys.argv[2]; vs=[a.split('=') for a in sys.argv[3].split()]; R=int(sys.argv[4]); K=int(sys.argv[5])
CXX=os.environ.get('CXX','g++'); CC=os.environ.get('CC','gcc'); CF=os.environ.get('CF','').split()
D=S+'/cmpt'; os.makedirs(D,exist_ok=True)
layer=lib=='layer'; num={'xml':os.environ.get('LX','2'),'json':'12'}[f] if layer else lib
def sh(c): subprocess.check_call(c)
def pad(a,b,seed):
    s=open(a).read(); rnd=random.Random(seed); n=[0]
    def g(m): n[0]+=1; return m.group(0)+(lambda z: '\t.skip %d, 0\n'%z if z else '')(16*rnd.randint(0,3))
    s=re.sub(r'^\t\.section\t\.text\.[^\n]*\n',g,s,flags=re.M); open(b,'w').write(s); assert n[0]>1,(a,n[0])
def build(i):
    n,d=vs[i]; src=d+'/Source'; t='%s/%s%s_%d'%(D,f,lib,i); parts=['c','q']+(['l'] if layer else [])
    sh([CC,'-O2','-ffunction-sections']+CF+['-I'+src,'-S','%s/tfs%s/tfs%s.c'%(src,f,f),'-o',t+'c.s'])
    sh([CXX,'-std=c++17','-O2','-ffunction-sections']+CF+['-DLIBRARY='+num,'-Dlib=lib'+num,'-DFORMAT="%s.h"'%f,'-DNDEBUG','-I'+src+'/Bench','-I'+src,'-I'+O,'-S',X+'/quick.cpp','-o',t+'q.s'])
    if layer:
        sh([CXX,'-std=c++17','-O2','-ffunction-sections']+CF+(['-DTFSJSON_SIMDJSON_NAMESPACE=tfsjson_simdjson'] if f=='json' else ['-Dtinyxml2=tfsxml_tinyxml2'])+['-I'+src,'-S',src+('/tfsjson/tfsjson_simdjson.cpp' if f=='json' else '/tfsxml/tfsxml_tinyxml2.cpp'),'-o',t+'l.s'])
    for k in range(K):
        o=[]
        for p in parts:
            g='%s%s.%d'%(t,p,k); pad(t+p+'.s',g+'.s',1000+k); sh([CXX,'-c',g+'.s','-o',g+'.o']); o.append(g+'.o')
        sh([CXX]+o+['-Wl,--gc-sections','-o','%s.%d'%(t,k)])
list(ThreadPoolExecutor(4).map(build,range(len(vs))))
best={}; turn=0
for r in range(R):
    for k in range(K):
        o=list(range(len(vs))); o=o[turn%len(vs):]+o[:turn%len(vs)]; turn+=1
        for i in o:
            p=subprocess.run(['%s/%s%s_%d.%d'%(D,f,lib,i,k),str(r%2)],capture_output=True,text=True)
            if p.returncode: print(vs[i][0],'code',p.returncode,p.stderr.strip())
            for j,x in enumerate(float(y) for y in p.stdout.rstrip().split('\t')[1:]):
                if x>best.get((i,k,j),0): best[(i,k,j)]=x
n=1+max(j for _,_,j in best)
print('%-16s'%(f+' '+lib)+''.join('%15s'%c for c in ('1Ko','100Ko','10Mo','longs','nombres' if f=='json' else 'attributs','petits','find')[:n]))
for i,(v,_) in enumerate(vs):
    l='%-16s'%v[:16]
    for j in range(n):
        m=sum(best[(i,k,j)] for k in range(K))/K; b=sum(best[(0,k,j)] for k in range(K))/K
        l+=' %6.0f (%+5.1f)'%(m,100*(m/b-1))
    print(l)
