import struct,sys,os
src,out=sys.argv[1],sys.argv[2]
b=open(src,'rb').read()
assert b[:8]==bytes.fromhex('d0cf11e0a1b11ae1')
ss=1<<struct.unpack_from('<H',b,30)[0]; mss=1<<struct.unpack_from('<H',b,32)[0]
nfat,dirstart,_,cutoff,mfstart,nmf,difstart,ndif=struct.unpack_from('<8I',b,44)
sec=lambda i:b[(i+1)*ss:(i+2)*ss]
difat=list(struct.unpack_from('<109I',b,76))
s=difstart
for _ in range(ndif):
    d=struct.unpack('<%dI'%(ss//4),sec(s)); difat+=d[:-1]; s=d[-1]
fat=[]
for i in difat[:nfat]: fat+=struct.unpack('<%dI'%(ss//4),sec(i))
def chain(s,table,get):
    r=[];n=0
    while s<0xfffffffa:
        r.append(get(s)); s=table[s]; n+=1
        assert n<=len(table)
    return b''.join(r)
dirs=chain(dirstart,fat,sec)
ents=[]
for o in range(0,len(dirs),128):
    e=dirs[o:o+128]
    nl=struct.unpack_from('<H',e,64)[0]
    name=e[:max(nl-2,0)].decode('utf-16le')
    typ=e[66]; start,size=struct.unpack_from('<II',e,116)
    ents.append((name,typ,start,size))
root=ents[0]
ministream=chain(root[2],fat,sec)
mf=chain(mfstart,fat,sec); minifat=struct.unpack('<%dI'%(len(mf)//4),mf)
A='0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
def msiname(n):
    r=''
    for c in n:
        v=ord(c)
        if 0x3800<=v<0x4800:
            v-=0x3800; r+=A[v&63]+A[v>>6]
        elif 0x4800<=v<0x4840: r+=A[v-0x4800]
        elif v==0x4840: r+='!'
        else: r+=c if c.isalnum() or c in '._!' else '#'
    return r
for k,(name,typ,start,size) in enumerate(ents):
    if typ!=2: continue
    if size<cutoff: data=chain(start,minifat,lambda i:ministream[i*mss:(i+1)*mss])[:size]
    else: data=chain(start,fat,sec)[:size]
    safe=f'{k:03d}_'+''.join(c if c.isalnum() or c in '._!' else '#' for c in msiname(name))[:80]
    open(os.path.join(out,safe),'wb').write(data)
    print(safe,size,data[:4])
