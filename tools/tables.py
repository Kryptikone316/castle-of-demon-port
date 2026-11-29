import re,json,struct,collections,os
# re/ next to tools/ (found from this file, or from the current folder when the code is pasted in)
S=os.environ.get('COD_RE') or next((d for d in (os.path.join(os.path.dirname(os.path.abspath(globals().get('__file__','-'))),'..','re'),'re') if os.path.isdir(d)),'re')+os.sep
L=open(S+'zg.asm').read().splitlines()
def extract(lo,hi,base,end):
    regs={};tab={}
    for l in L[lo:hi]:
        m=re.match(r'\s*[0-9a-f]+:\s+mov\s+(e..),0x(4[0-5][0-9a-f]{4})$',l)
        if m: regs[m[1]]=int(m[2],16); continue
        m=re.match(r'\s*[0-9a-f]+:\s+mov\s+(?:DWORD PTR )?ds:0x([0-9a-f]+),(0x4[0-5][0-9a-f]{4}|e..)$',l)
        if m:
            a=int(m[1],16)
            if base<=a<end:
                v=int(m[2],16) if m[2].startswith('0x') else regs.get(m[2])
                tab[(a-base)//4]=v
    return tab
T={'op':extract(70200,70600,0x4662e8,0x4662e8+4*256),
   'get':extract(35330,35800,0x60a508,0x60a508+4*1024),
   'set':extract(35795,36160,0x7d72d8,0x7d72d8+4*1024)}
for k,v in T.items(): print(k,len(v),'idx',min(v),'-',max(v),'unresolved',sum(1 for x in v.values() if x is None))
# op 13 (play_sound) is stored unconditionally and then replaced by the empty handler
# on a branch (probably when sound is off): keep the real one.
T['op'][13]=0x432970
json.dump(T,open(S+'tables.json','w'))
