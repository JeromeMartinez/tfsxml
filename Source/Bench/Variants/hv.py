# hv.py "variantes" places tours : tfsjson, variantes json/v/<nom>.c (J0 : entete h0, les autres : entete de la branche) ; banc d'essai (C et C++), puis documents de formes variees, lecture complete (mode 0) ou des noms seulement (mode 1) ; places des fonctions au hasard, ordre tournant
import sys,os,subprocess,math,glob
vs,K,R=sys.argv[1].split(),int(sys.argv[2]),int(sys.argv[3]); CF=os.environ.get('CF','').split(); env=dict(os.environ,PADMAX='255')
V='Variants/'; D=V+'hv/'; os.makedirs(D,exist_ok=True)
def sh(c): subprocess.check_call(c)
if not os.path.isdir(V+'jp/g'): sh(['python3',V+'jp/genj.py',V+'jp/g'])
files=sorted(glob.glob(V+'jp/g/*.json')); jobs=[]; H=lambda v: V+'json/h0' if v=='J0' else '..'
for h in {H(v) for v in vs}:
    n='old' if 'h0' in h else 'new'
    for l in '01': sh(['g++','-std=c++17','-O2']+CF+['-DLIBRARY='+l,'-DFORMAT="json.h"']+(['-I'+h] if n=='old' else [])+['-I..','-I.','-c','bench.cpp','-o','%sb%s_%s.o'%(D,l,n)])
    sh(['g++','-std=c++17','-O2','-DJSON']+CF+['-I'+h,'-c',V+'jp/part.cpp','-o',D+'p_%s.o'%n])
for v in vs:
    n='old' if v=='J0' else 'new'
    sh(['gcc','-O2','-ffunction-sections']+CF+['-I'+H(v)+'/tfsjson','-S','%sjson/v/%s.c'%(V,v),'-o',D+v+'.s'])
    for k in range(K):
        p='%s%s.%d'%(D,v,k)
        jobs.append('python3 %spadv.py %s%s.s %s.s %d && gcc -c %s.s -o %s.o && for x in b0 b1 p; do g++ %s${x}_%s.o %s.o -o %s.$x || exit 1; done; rm -f %s.s %s.o'%(V,D,v,p,k,p,p,D,n,p,p,p,p))
subprocess.run(['xargs','-P',str(os.cpu_count()),'-d','\n','-n','1','bash','-c'],input='\n'.join(jobs),text=True,check=True,env=env)
best={}; turn=0
def note(key,xs):
    for i,x in enumerate(xs):
        if x>best.get(key+(i,),0): best[key+(i,)]=x
for r in range(R):
    for k in range(K):
        for what in ('b0','b1','p0','p1'):
            o=vs[turn%len(vs):]+vs[:turn%len(vs)]; turn+=1
            for v in o:
                if what[0]=='b':
                    out=subprocess.run(['%s%s.%d.%s'%(D,v,k,what),str(r%2)],capture_output=True,text=True).stdout
                    note((what,v,k),[float(y) for y in out.rstrip().split('\t')[1:8]])
                else:
                    out=subprocess.run(['%s%s.%d.p'%(D,v,k),what[1],'8']+files,capture_output=True,text=True).stdout
                    note((what,v,k),[float(l.split()[-1]) for l in out.splitlines()])
mean=lambda w,v,i: sum(best.get((w,v,k,i),0) for k in range(K))/K
for w,t in (('b0','C'),('b1','C++')):
    print('REF JSON '+t)
    for v in vs:
        l='REF %-7s'%v
        for i in range(7):
            x=[best.get((w,v,k,i),0) for k in range(K)]; m=sum(x)/K; b=mean(w,vs[0],i)
            l+=' %5d (%+5.1f) ±%.1f'%(m,100*(m/b-1) if b else 0,50*(max(x)-min(x))/m if m else 0)
        print(l)
for w,t in (('p0','tout'),('p1','noms')):
    for v in vs[1:]:
        r=[mean(w,v,i)/mean(w,vs[0],i) for i in range(len(files))]
        print('REF DOC %s %-4s %+5.1f : %s'%(t,v,100*(math.exp(sum(map(math.log,r))/len(r))-1),' '.join('%s %+.1f'%(os.path.basename(f)[:-5],100*(x-1)) for f,x in zip(files,r))))
