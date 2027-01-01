# hgp.py places tours : lecture complete ou partielle de documents JSON de formes variees (jp/genj.py), versions precedente (old) et nouvelle (new), API C ; places des fonctions au hasard, ordre tournant
import sys,os,subprocess,math,glob
K,R=int(sys.argv[1]),int(sys.argv[2]); CF=os.environ.get('CF','').split(); env=dict(os.environ,PADMAX='255')
V='Variants/'; D=V+'gp/'; os.makedirs(D,exist_ok=True)
def sh(c): subprocess.check_call(c)
if not os.path.isdir(V+'jp/g'): sh(['python3',V+'jp/genj.py',V+'jp/g'])
files=sorted(glob.glob(V+'jp/g/*.json')); jobs=[]
for v,(c,h) in {'old':(V+'json/v/J0.c',V+'json/h0'),'new':('../tfsjson/tfsjson.c','..')}.items():
    sh(['gcc','-O2','-ffunction-sections']+CF+['-I'+h+'/tfsjson','-S',c,'-o',D+v+'.s'])
    sh(['g++','-std=c++17','-O2','-DJSON']+CF+['-I'+h,'-c',V+'jp/part.cpp','-o',D+'part_%s.o'%v])
    for k in range(K):
        p='%s%s.%d'%(D,v,k)
        jobs.append('python3 %spadv.py %s%s.s %s.s %d && gcc -c %s.s -o %s.o && g++ %spart_%s.o %s.o -o %s && rm -f %s.s %s.o'%(V,D,v,p,k,p,p,D,v,p,p,p,p))
subprocess.run(['xargs','-P',str(os.cpu_count()),'-d','\n','-n','1','bash','-c'],input='\n'.join(jobs),text=True,check=True,env=env)
best={}; turn=0
for r in range(R):
    for k in range(K):
        for m in range(4):
            turn+=1
            for v in (('old','new') if turn&1 else ('new','old')):
                out=subprocess.run(['%s%s.%d'%(D,v,k),str(m),'8']+files,capture_output=True,text=True).stdout.splitlines()
                for i,l in enumerate(out):
                    x=float(l.split()[-1])
                    if x>best.get((v,m,k,i),0): best[v,m,k,i]=x
        turn+=1
def mean(v,m,i): return sum(best[v,m,k,i] for k in range(K))/K
for m in range(4):
    r=[mean('new',m,i)/mean('old',m,i) for i in range(len(files))]
    print('REF partiel mode %d : %+5.1f %%  (%s)'%(m,100*(math.exp(sum(map(math.log,r))/len(r))-1),' '.join('%s %+.1f'%(os.path.basename(f)[:-5],100*(x-1)) for f,x in zip(files,r))))
