# gen.py dossier : documents XML generes, de formes frequentes (flux RSS a CDATA, HTML protege, textes courts et moyens, commentaires, attributs longs)
import random,sys,os
random.seed(5); S=sys.argv[1]+'/'; os.makedirs(S,exist_ok=True); N=400000
W="the of and to in is that it was for on are as with his they at be this have from or one had by word but not what all were we when your can said there use an each which she do how their if will up other about out many then them these so some her would make like him into time has look two more write go see number no way could people my than first water been call who oil its now find long down day did get come made may part".split()
def words(n): return ' '.join(random.choice(W) for _ in range(n))
def html(n):
    o=''
    while len(o)<n: o+='<p>'+words(random.randint(3,60))+(' &amp; ' if random.random()<.3 else ' ')+'<a href="http://x.y/%d">'%random.randint(1,9999)+words(2)+'</a></p>\n'
    return o
def write(name,begin,end,item):
    o='<?xml version="1.0"?>\n'+begin+'\n'
    while len(o)<N: o+=item()
    open(S+name+'.xml','w').write(o+end+'\n')
write('rss','<rss version="2.0"><channel>','</channel></rss>',lambda:'<item>\n  <title><![CDATA['+words(random.randint(2,9))+']]></title>\n  <guid>%d</guid>\n  <description><![CDATA['%random.randint(1,10**9)+html(random.randint(50,2500))+']]></description>\n</item>\n')
write('html','<feed>','</feed>',lambda:'<entry><id>%d</id><content type="html">'%random.randint(1,10**9)+html(random.randint(50,2500)).replace('&','&amp;').replace('<','&lt;').replace('>','&gt;').replace('"','&quot;')+'</content></entry>\n')
def moyens():
    t=words(random.randint(1,12))
    if random.random()<.4: t=t.replace(' ',random.choice([' &amp; ','&#233; ',' &lt;',"&apos;s "]),1)
    return '<e>'+t+'</e><f a="'+words(random.randint(1,9))+'"/>\n'
write('moyens','<list>','</list>',moyens)
write('cdatatexte','<list>','</list>',lambda:'<item><name>'+words(2)+'</name><text><![CDATA['+words(random.randint(3,300))+']]></text></item>\n')
def comments():
    o='<!-- '+words(random.randint(3,40))+(' -> ' if random.random()<.1 else ' ')+words(3)+' -->\n<item id="%d"><name>'%random.randint(1,99999)+words(2)+'</name></item>\n'
    if random.random()<.2: o+='<!-- <item id="%d"><name>'%random.randint(1,9999)+words(3)+'</name><b/></item> -->\n'
    return o
write('comments','<list>','</list>',comments)
write('svg','<svg>','</svg>',lambda:'<path id="p%d" d="M'%random.randint(1,9999)+' '.join('%.2f,%.2f'%(random.random()*500,random.random()*500) for _ in range(random.randint(2,60)))+'" style="fill:#%06x;stroke:none"/>\n'%random.randrange(1<<24))
write('champs','<list>','</list>',lambda:'<field name="'+'_'.join(random.choice(W) for _ in range(random.randint(2,6)))+'" type="xs:%s">'%random.choice(['string','integer','dateTime'])+words(random.randint(3,7))+'</field>\n')
