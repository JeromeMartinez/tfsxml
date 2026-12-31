# genj.py dossier : documents JSON generes, de formes frequentes, avec et sans indentation
import random,sys,os,json,hashlib
random.seed(7); S=sys.argv[1]+'/'; os.makedirs(S,exist_ok=True); N=300000
W="the of and to in is that it was for on are as with his they at be this have from or one had by word but not what all were we when your can said there use an each which she do how their if will up other about out many then them these so some her would make like him into time has look two more write go see number no way could people my than first water been call who oil its now find long down day did get come made may part".split()
def words(n): return ' '.join(random.choice(W) for _ in range(n))
def ident(n): return '_'.join(random.choice(W) for _ in range(n))
def date(): return '20%02d-%02d-%02dT%02d:%02d:%02dZ'%(random.randint(10,26),random.randint(1,12),random.randint(1,28),random.randint(0,23),random.randint(0,59),random.randint(0,59))
def user():
    n=ident(2); return {'login':n,'id':random.randint(1,10**8),'avatar_url':'https://example.com/u/%d?v=4'%random.randint(1,10**8),'url':'https://example.com/users/'+n,'type':random.choice(['User','Organization']),'site_admin':random.random()<.05}
def repo():
    n=ident(2); return {'id':random.randint(1,10**9),'name':n,'full_name':ident(1)+'/'+n,'private':random.random()<.2,'owner':user(),'html_url':'https://example.com/'+n,'description':None if random.random()<.2 else words(random.randint(2,14)),'fork':random.random()<.3,'created_at':date(),'updated_at':date(),'size':random.randint(0,10**6),'stargazers_count':random.randint(0,5000),'language':random.choice(['C','C++','Python',None]),'topics':[random.choice(W) for _ in range(random.randint(0,4))],'open_issues':random.randint(0,99),'default_branch':'main'}
def many(f):
    o=[]; s=0
    while s<N: x=f(); s+=len(json.dumps(x)); o.append(x)
    return o
def write(name,o,**k): open(S+name+'.json','w').write(json.dumps(o,**k)+'\n')
api=many(repo); write('api_compact',api,separators=(',',':')); write('api_2',api,indent=2); write('api_4',api,indent=4); write('api_tab',api,indent='\t'); write('api_ligne',api)
def track(t): return {'@type':t,'StreamOrder':str(random.randint(0,9)),'ID':str(random.randint(1,99)),'Format':random.choice(['AVC','AAC','PCM','ProRes']),'Format_Settings_CABAC':random.choice(['Yes','No']),'CodecID':random.choice(['avc1','mp4a-40-2']),'Duration':'%.3f'%(random.random()*9999),'BitRate':str(random.randint(10**5,10**8)),'Width':str(random.choice([1280,1920,3840])),'FrameRate':'%.3f'%random.choice([23.976,25,29.97]),'FrameCount':str(random.randint(1,10**6)),'Default':'Yes'}
media=many(lambda:{'media':{'@ref':'/'.join(['']+[ident(2) for _ in range(3)])+'.mp4','track':[track(t) for t in ('General','Video','Audio')]}}); write('media',media,separators=(',',':')); write('media_1',media,indent=1)
write('geo',{'type':'FeatureCollection','features':[{'type':'Feature','properties':{'name':words(2)},'geometry':{'type':'Polygon','coordinates':[[[round(random.random()*360-180,6),round(random.random()*180-90,6)] for _ in range(random.randint(5,200))]]}} for _ in range(130)]},separators=(',',':'))
def package():
    n=ident(random.randint(1,3)); r={'version':'%d.%d.%d'%(random.randint(0,20),random.randint(0,20),random.randint(0,20)),'resolved':'https://registry.example.com/%s/-/%s.tgz'%(n,n),'integrity':'sha512-'+hashlib.sha512(n.encode()).hexdigest()[:88]}
    if random.random()<.5: r['dev']=True
    if random.random()<.5: r['dependencies']={ident(random.randint(1,3)):'^%d.%d.0'%(random.randint(0,20),random.randint(0,20)) for _ in range(random.randint(1,6))}
    return 'node_modules/'+n,r
write('lock',{'name':'x','lockfileVersion':3,'packages':dict(package() for _ in range(1100))},indent=2)
write('log',many(lambda:{'time':date(),'level':random.choice(['info','warn','error','debug']),'msg':words(random.randint(2,12)),'status':random.choice([200,204,301,404,500]),'ms':round(random.random()*500,2),'path':'/'+'/'.join(random.choice(W) for _ in range(random.randint(1,4))),'ip':'10.0.%d.%d'%(random.randint(0,255),random.randint(1,254))}),separators=(',',':'))
write('messages',{'.'.join(random.choice(W) for _ in range(random.randint(2,5)))+str(i):words(random.randint(1,15)) for i in range(5000)},indent=4)
write('stats',many(lambda:{'x':random.randint(0,1000),'y':random.randint(0,1000),'v':round(random.random(),3),'ok':random.random()<.5}),separators=(',',':'))
write('stats_2',many(lambda:{'x':random.randint(0,1000),'y':random.randint(0,1000),'v':round(random.random(),3),'ok':random.random()<.5}),indent=2)
