# win_doc.py "variantes" tours : documents de formes variees avec les programmes p/<variante>_<place>.exe ; moyenne sur les places, comme hv.py
import sys,subprocess,glob,math,os
vs,R=sys.argv[1].split(),int(sys.argv[2]); K=4; V='Variants/'
subprocess.check_call([sys.executable,V+'jp/genj.py',V+'jp/g']); files=sorted(f.replace('\\','/') for f in glob.glob(V+'jp/g/*.json')); best={}; turn=0
for r in range(R):
    for k in range(K):
        for m in '01':
            o=vs[turn%len(vs):]+vs[:turn%len(vs)]; turn+=1
            for v in o:
                out=subprocess.run(['p/%s_%d.exe'%(v,k),m,'8']+files,capture_output=True,text=True).stdout
                for i,l in enumerate(out.splitlines()): best[m,v,k,i]=max(best.get((m,v,k,i),0),float(l.split()[-1]))
mean=lambda m,v,i: sum(best[m,v,k,i] for k in range(K))/K
for m,t in (('0','tout'),('1','noms')):
    for v in vs[1:]:
        r=[mean(m,v,i)/mean(m,vs[0],i) for i in range(len(files))]
        print('REF DOC %s %-4s %+5.1f : %s'%(t,v,100*(math.exp(sum(map(math.log,r))/len(r))-1),' '.join('%s %+.1f'%(os.path.basename(f)[:-5],100*(x-1)) for f,x in zip(files,r))))
