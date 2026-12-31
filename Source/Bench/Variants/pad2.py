# pad2.py entree.s sortie.s graine : comme pad.py, pour les fonctions C++ (sections .text._Z...)
import sys,re,random
s=open(sys.argv[1]).read(); random.seed(int(sys.argv[3])); n=0
def f(m):
    global n; n+=1
    return m.group(0)+'\t.skip %d, 0\n'%(16*random.randint(1,4))
s=re.sub(r'^\t\.section\t\.text\._Z[^\n]*\n',f,s,flags=re.M)
open(sys.argv[2],'w').write(s); sys.exit(n<15)
