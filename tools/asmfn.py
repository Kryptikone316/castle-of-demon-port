"""asmfn.py ADDR... : print the whole function containing each address (between int3 padding), compacted."""
import re,sys,os
L=open(os.path.dirname(os.path.abspath(__file__))+'/../re/zg.asm').read().splitlines()
A={}
for n,l in enumerate(L):
    m=re.match(r'\s*([0-9a-f]+):\t',l)
    if m: A[int(m[1],16)]=n
for a in sys.argv[1:]:
    n=A[int(a,16)]; s=n; e=n
    while s>0 and not L[s-1].endswith('int3') : s-=1
    while e<len(L)-1 and not L[e].endswith('int3'): e+=1
    print(f'###### function at {L[s].split(":")[0].strip()} ({e-s} instructions)')
    for l in L[s:e]:
        print(re.sub(r'DWORD PTR |QWORD PTR ','',l.strip().replace(':\t',': ')))
