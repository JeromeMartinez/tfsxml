# padv.py entree.s sortie.s graine : place de chaque fonction tiree au hasard (decalage de 16 a 64 octets)
import sys,re,random,os
s=open(sys.argv[1]).read(); random.seed(int(sys.argv[3]))
seen=set()
def f(m):
    if m.group(1) in seen: return m.group(0)
    seen.add(m.group(1)); return m.group(0)+'\t.skip %d, 0\n'%(16*random.randint(1,int(os.environ.get("PADMAX","4"))))
s=re.sub(r'^\t\.section\t(\.text\.tfs(?:xml|json)_[^\s,]*)[^\n]*\n',f,s,flags=re.M)
open(sys.argv[2],'w').write(s); sys.exit(len(seen)<15)
