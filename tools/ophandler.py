"""ophandler.py OP... : print the handler(s) for opcode numbers, with names."""
import sys,os,json,csv,re,subprocess
here=os.path.dirname(os.path.abspath(__file__))
T=json.load(open(here+'/../re/tables.json'))
F=list(csv.reader(open(here+'/../re/zge-ref/func.csv',encoding='utf-8')))
sys.path.insert(0,here); exec(open(here+'/fn.py').read().split("if __name__")[0])
for o in map(int,sys.argv[1:]):
    a=T['op'][str(o)]
    body=[re.sub(r'DWORD PTR |QWORD PTR ','',re.sub(r'^([0-9a-f]+):\s+',r'\1 ',l)) for l in fn(a,1500)]
    body=[l for l in body if not re.search(r'\bnop\b|lea\s+ecx,\[ecx\+0x0\]',l)]
    print(f'#### op {o} {F[o-1][0]} [{",".join(F[o-1][2:6])}] ({len(body)})')
    print('\n'.join(body))
