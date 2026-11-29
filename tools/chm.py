import struct,sys,os
src,out=sys.argv[1],sys.argv[2]
b=open(src,'rb').read()
assert b[:4]==b'ITSF'
diroff,dirlen=struct.unpack_from('<QQ',b,0x48); content0,=struct.unpack_from('<Q',b,0x58)
assert b[diroff:diroff+4]==b'ITSP'
hlen,=struct.unpack_from('<I',b,diroff+8); csize,=struct.unpack_from('<I',b,diroff+16); nch,=struct.unpack_from('<I',b,diroff+0x2c)
files={}
def enc(p):
    v=0
    while True:
        c=b[p]; p+=1; v=(v<<7)|(c&0x7f)
        if c<128: return v,p
for k in range(nch):
    o=diroff+hlen+k*csize
    if b[o:o+4]!=b'PMGL': continue
    free,=struct.unpack_from('<I',b,o+4); p=o+20
    while p<o+csize-free:
        n,p=enc(p); name=b[p:p+n].decode('utf-8','replace'); p+=n
        sec,p=enc(p); off,p=enc(p); ln,p=enc(p); files[name]=(sec,off,ln)
def raw(n):
    sec,off,ln=files[n]; assert sec==0; return b[content0+off:content0+off+ln]
base='::DataSpace/Storage/MSCompressed/'
cd=raw(base+'ControlData')
_,sig,ver,rint,win=struct.unpack_from('<I4sIII',cd,0)
assert sig==b'LZXC'
if ver==2: rint*=0x8000; win*=0x8000
rt=raw(base+'Transform/{7FC28940-9D31-11D0-9B27-00A0C91E9C7C}/InstanceData/ResetTable')
_,ne,esz,thl,ulen,clen,blen=struct.unpack_from('<IIIIQQQ',rt,0)
offs=[struct.unpack_from('<Q',rt,thl+i*esz)[0] for i in range(ne)]
comp=raw(base+'Content')
wbits=win.bit_length()-1
slots={15:30,16:32,17:34,18:36,19:38,20:42,21:50}[wbits]
extra=[]; 
for i in range(52): extra.append(0 if i<4 else min((i-2)//2,17))
pbase=[0]
for i in range(51): pbase.append(pbase[-1]+(1<<extra[i]))
class Bits:
    def __init__(s,d): s.d=d; s.p=0; s.buf=0; s.n=0
    def fill(s,k):
        while s.n<k:
            w=(s.d[s.p] if s.p<len(s.d) else 0)|((s.d[s.p+1] if s.p+1<len(s.d) else 0)<<8)
            s.p+=2; s.buf=(s.buf<<16)|w; s.n+=16
    def get(s,k):
        if k==0: return 0
        s.fill(k); s.n-=k; v=s.buf>>s.n; s.buf&=(1<<s.n)-1; return v
    def align(s):
        s.get(s.n%16)
def huff(lens):
    code=0; t={}
    for L in range(1,17):
        for sym,l in enumerate(lens):
            if l==L: t[(L,code)]=sym; code+=1
        code<<=1
    return t
def dec(bs,t):
    c=0
    for L in range(1,17):
        c=(c<<1)|bs.get(1)
        s=t.get((L,c))
        if s is not None: return s
    raise ValueError('bad huffman code')
def readlens(bs,lens,a,z):
    pre=huff([bs.get(4) for _ in range(20)]); i=a
    while i<z:
        s=dec(bs,pre)
        if s==17:
            n=bs.get(4)+4; lens[i:i+n]=[0]*n; i+=n
        elif s==18:
            n=bs.get(5)+20; lens[i:i+n]=[0]*n; i+=n
        elif s==19:
            n=bs.get(1)+4; v=(lens[i]-dec(bs,pre))%17; lens[i:i+n]=[v]*n; i+=n
        else:
            lens[i]=(lens[i]-s)%17; i+=1
outbuf=bytearray()
per=rint//blen
for start in range(0,ne,per):
    total=min(rint,ulen-start*blen)
    if total<=0: break
    end=offs[start+per] if start+per<ne else clen
    bs=Bits(comp[offs[start]:end]); out_=bytearray()
    R=[1,1,1]; ml=[0]*(256+slots*8); ll=[0]*249
    if bs.get(1): bs.get(32)
    remaining=0; btype=0; nextframe=0x8000
    while len(out_)<total:
        if remaining==0:
            if btype==3 and (blocksize&1): bs.p+=1
            btype=bs.get(3); blocksize=(bs.get(16)<<8)|bs.get(8); remaining=blocksize
            if btype==3:
                if bs.n==0: bs.get(16)
                else: bs.buf=0; bs.n=0
                R=list(struct.unpack_from('<III',bs.d,bs.p)); bs.p+=12
            else:
                if btype==2: alt=huff([bs.get(3) for _ in range(8)])
                elif btype!=1: raise ValueError('block type %d'%btype)
                readlens(bs,ml,0,256); readlens(bs,ml,256,256+slots*8); mt=huff(ml)
                readlens(bs,ll,0,249); lt=huff(ll)
        lim=min(total,nextframe)
        if btype==3:
            n=min(remaining,lim-len(out_)); out_+=bs.d[bs.p:bs.p+n]; bs.p+=n; remaining-=n
        else:
            while remaining>0 and len(out_)<lim:
                s=dec(bs,mt)
                if s<256: out_.append(s); remaining-=1; continue
                s-=256; L=s&7; slot=s>>3
                if L==7: L+=dec(bs,lt)
                L+=2
                if slot==0: o=R[0]
                elif slot==1: o=R[1]; R[1]=R[0]; R[0]=o
                elif slot==2: o=R[2]; R[2]=R[0]; R[0]=o
                else:
                    e=extra[slot]; v=pbase[slot]-2
                    if btype==2 and e>=3:
                        v+=bs.get(e-3)<<3; v+=dec(bs,alt)
                    else: v+=bs.get(e)
                    o=v; R=[o,R[0],R[1]]
                for _ in range(L): out_.append(out_[-o])
                remaining-=L
        if len(out_)>=nextframe:
            nextframe+=0x8000
            if len(out_)<total and not (btype==3 and remaining>0): bs.align()
    outbuf+=out_[:total]
print('uncompressed',len(outbuf),'of',ulen)
n=0
for name,(sec,off,ln) in files.items():
    if name.startswith('::') or name.endswith('/') or not ln: continue
    data=outbuf[off:off+ln] if sec==1 else b[content0+off:content0+off+ln]
    rel=os.path.normpath('/'+name).lstrip('/')
    if rel.startswith(('#','$')): continue
    p=os.path.join(out,rel); os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'wb').write(data); n+=1
print('wrote',n,'files')
