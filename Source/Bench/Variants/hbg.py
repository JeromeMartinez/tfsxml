# hbg.py places tours : banc d'essai, versions publiee (old) et finale (new), C et C++ ; places des fonctions au hasard, ordre tournant ; moyenne sur les places du meilleur des tours
import sys,os,subprocess
K,R=int(sys.argv[1]),int(sys.argv[2]); CF=os.environ.get('CF','').split(); env=dict(os.environ,PADMAX='255')
V='Variants/'; D=V+'g/'; os.makedirs(D,exist_ok=True); F=os.environ.get('F','json xml').split()
def sh(c): subprocess.check_call(c)
jobs=[]; progs=[]
for f,old in (('json','J0'),('xml','T0')):
    if f not in F: continue
    lib={'old':('%s%s/v/%s.c'%(V,f,old),'%s%s/h0/tfs%s'%(V,f,f)),'new':('../tfs%s/tfs%s.c'%(f,f),'../tfs'+f)}
    for v,(c,h) in lib.items():
        sh(['gcc','-O2','-ffunction-sections']+CF+['-I'+h,'-S',c,'-o','%s%s_%s.s'%(D,f,v)])
        for l in '01': sh(['g++','-std=c++17','-O2']+CF+['-DLIBRARY='+l,'-DFORMAT="%s.h"'%f]+(['-I%s%s/h0'%(V,f)] if v=='old' else [])+['-I..','-I.','-c','bench.cpp','-o','%sb_%s_%s_%s.o'%(D,f,l,v)])
        for k in range(K):
            p='%s%s_%s.%d'%(D,f,v,k)
            jobs.append('python3 %spadv.py %s%s_%s.s %s.s %d && gcc -c %s.s -o %s.o && for l in 0 1; do g++ %sb_%s_$l_%s.o %s.o -o %s.$l || exit 1; done; rm -f %s.s %s.o'%(V,D,f,v,p,k,p,p,D,f,v,p,p,p,p))
subprocess.run(['xargs','-P',str(os.cpu_count()),'-d','\n','-n','1','bash','-c'],input='\n'.join(jobs).replace('$l_','${l}_'),text=True,check=True,env=env)
best={}; turn=0
for r in range(R):
    for k in range(K):
        for f in F:
            for l in '01':
                turn+=1
                for v in (('old','new') if turn&1 else ('new','old')):
                    out=subprocess.run(['%s%s_%s.%d.%s'%(D,f,v,k,l),str(r%2)],capture_output=True,text=True).stdout
                    for i,x in enumerate(float(y) for y in out.rstrip().split('\t')[1:8]):
                        if x>best.get((f,l,v,k,i),0): best[f,l,v,k,i]=x
        turn+=1
for f in F:
    for l in '01':
        print('REF %s %s'%(f.upper(),('C','C++')[int(l)]))
        for v in ('old','new'):
            t='REF %-7s'%v
            for i in range(7):
                x=[best.get((f,l,v,k,i),0) for k in range(K)]; m=sum(x)/K; b=sum(best.get((f,l,'old',k,i),0) for k in range(K))/K
                t+=' %5d (%+5.1f) ±%.1f'%(m,100*(m/b-1) if b else 0,50*(max(x)-min(x))/m if m else 0)
            print(t)
