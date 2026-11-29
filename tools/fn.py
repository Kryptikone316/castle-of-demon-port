import re,json,sys,os
S=os.environ.get('COD_RE') or os.path.join(os.path.dirname(os.path.abspath(globals().get('__file__','tools/x'))),'..','re')+os.sep
L=open(S+'zg.asm').read().splitlines()
A={}
for n,l in enumerate(L):
    m=re.match(r'\s*([0-9a-f]+):\t(.*)',l)
    if m: A[int(m[1],16)]=n
def fn(addr,limit=400):
    out=[]
    n=A[addr]
    for l in L[n:n+limit]:
        t=l.split('\t',1)[1].strip() if '\t' in l else l
        if t=='int3': break
        out.append(l.strip())
    return out
if __name__=='__main__':
    for a in sys.argv[1:]:
        print('######',a)
        print('\n'.join(fn(int(a,16))))
