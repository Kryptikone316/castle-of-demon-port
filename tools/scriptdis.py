"""scriptdis.py <scene.evt> [ids...] : list script events with ZGE's command and variable names.
Needs the local-only reference files in re/zge-ref (func.csv: line number = opcode)."""
import sys,struct,csv,os,re
here=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,here)
from rec import load
FUNC=list(csv.reader(open(here+'/../re/zge-ref/func.csv',encoding='utf-8')))
# the unpacked game folder (it holds zg.exe): COD_GAME, or gamedata/akumanoshiro
GAME=os.environ.get('COD_GAME',os.path.join(here,'..','gamedata','akumanoshiro'))
exe=open(GAME+'/zg.exe','rb').read()
def var(i):
    if i==0: return '0?'
    if i<100 or 600<=i<640:
        s=exe[0x61270+8*i:0x61278+8*i].split(b'\0')[0]
        return s.decode('latin1') if s else f'#{i}'
    for lo,hi,p in ((100,164,'b'),(200,264,'i'),(300,332,'l'),(400,440,'f'),(500,600,'g')):
        if lo<=i<hi: return f'{p}{i-lo}'
    return f'#{i}'
def num(v): return ('%g'%(v/100))
def show(op,a):
    r=FUNC[op-1]; name=r[0]; types=r[2:6]; out=[]
    for k,t in enumerate(types):
        v=a[k]
        if t=='n': continue
        if t=='v':
            # a variable operand that names the source of the following constant may be empty
            out.append(var(v) if v else '-')
        elif t=='f': out.append(num(v))
        elif t=='e': out.append(f'@{v}')
        elif t=='s': out.append(f'->{v}')
        else: out.append(str(v))
    return name,' '.join(out)
if __name__=='__main__':
    b,names,recs=load(sys.argv[1])
    want=[int(x) for x in sys.argv[2:]]
    for i,r in enumerate(recs):
        if struct.unpack_from('<i',r)[0]!=200: continue
        if want and i not in want: continue
        v=struct.unpack_from('<256i',r,4)
        ins=[v[L*5:L*5+5] for L in range(50)]
        if not any(any(x) for x in ins): continue
        # only script data events: every opcode must be in range
        if any(x[0]<0 or x[0]>len(FUNC) for x in ins): continue
        last=max(L for L,x in enumerate(ins) if x[0])
        print(f'== event {i}  {names.get(i,("",""))[1]}')
        for L in range(last+1):
            x=ins[L]
            if x[0]==0: continue
            n,s=show(x[0],x[1:])
            print(f'  {L:2d}  {n:<16s} {s}')
