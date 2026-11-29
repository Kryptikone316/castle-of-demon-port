import struct,sys,collections,glob
sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from rec import load
ops=collections.Counter(); where={}; types=collections.Counter(); nscript=0; beyond=0
files=[f for f in glob.glob('*/*.evt')]
for f in files:
    b,names,recs=load(f)
    for i,r in enumerate(recs):
        if not any(r): continue
        v=struct.unpack('<258i',r); types[v[0]]+=1
        if v[0]!=200: continue
        nscript+=1
        for L in range(51):
            ins=v[1+L*5:6+L*5]
            if ins[0]==0: continue
            ops[ins[0]]+=1; where.setdefault(ins[0],(f,i,L+1,ins))
print(files); print('record types',dict(types),'scripts',nscript)
print(len(ops),'distinct opcodes')
for o in sorted(ops): 
    f,i,L,ins=where[o]; print(f'{o:4d} x{ops[o]:5d}  e.g. {f.split("/")[0]}:{i} line {L} {list(ins)}')
