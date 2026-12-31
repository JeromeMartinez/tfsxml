# pad.py entree.s sortie.s graine : place de chaque fonction tiree au hasard (decalage de 0 a 48 octets, ordre des fonctions melange)
import sys,re,random
s=open(sys.argv[1]).read(); random.seed(int(sys.argv[3]))
n=0
def f(m):
    global n; n+=1
    return m.group(0)+'\t.skip %d, 0\n'%(16*random.randint(1,4))
s=re.sub(r'^\t\.section\t\.text\.tfsxml_[^\n]*\n',f,s,flags=re.M)
open(sys.argv[2],'w').write(s); sys.exit(n<20)
