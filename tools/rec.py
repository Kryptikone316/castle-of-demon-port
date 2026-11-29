import struct,sys,re,collections
def load(path):
    b=open(path,'rb').read()
    names={}
    for l in open(path+'$_',encoding='cp932'):
        m=re.match(r'^([■□])(\d+)\)(.*)',l.rstrip())
        if m: names[int(m[2])]=(m[1],m[3])
    nrec=(len(b)-24)//1032
    recs=[b[24+i*1032:24+(i+1)*1032] for i in range(nrec)]
    return b,names,recs
if __name__=='__main__':
    b,names,recs=load(sys.argv[1])
    print('header',struct.unpack('<6i',b[:24]),'nrec',len(recs),'tail',len(b)-24-1032*len(recs), b[24+1032*len(recs):].hex())
    types=collections.Counter()
    for i,r in enumerate(recs):
        t=struct.unpack('<i',r[:4])[0]; types[t]+=1
        if len(sys.argv)==2 and any(r):
            last=max(k for k,c in enumerate(r) if c)
            print(i,t,'last=%d'%last,names.get(i,('',''))[1])
    print(types)
    for a in sys.argv[2:]:
        i=int(a); r=recs[i]
        v=struct.unpack('<258i',r)
        last=max([k for k,c in enumerate(v) if c] or [0])
        print('---',i,names.get(i))
        for k in range(0,last+1,8):
            print(f"{k:4d}: "+' '.join(f"{x:6d}" if abs(x)<100000 else f"{x&0xffffffff:08x}" for x in v[k:k+8]))
