"""stageobjs.py scene.evt : drawing events, and the characters that are active or asleep at the start."""
import sys,struct,collections,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from rec import load
b,names,recs=load(sys.argv[1]); total,nd,ndata,nch,start,_=struct.unpack('<6i',b[:24])
g=lambda r,o:struct.unpack_from('<i',r,o)[0]
print('--- drawing events')
for i in range(nd):
    r=recs[i]
    if g(r,0)>=300: print(f'{i:3d} state {g(r,0)} kind {g(r,0x404):2d} action {g(r,0xd4)} script {g(r,0x11c):3d} layer {g(r,0x24):3d} init {g(r,4)},{g(r,8)} bmp {g(r,0xc4)} b0={g(r,0x14c)} b1={g(r,0x150)} | {names.get(i,("",""))[1]}')
print('--- characters, state >= asleep, grouped by script/action/layer/draw method')
G=collections.defaultdict(list)
for i in range(start,total):
    r=recs[i]
    if g(r,0)>=300: G[(g(r,0),g(r,0x404),g(r,0xd4),g(r,0x11c),g(r,0x24),g(r,0xc0))].append(i)
for k,v in sorted(G.items(),key=lambda kv:kv[1][0]):
    i=v[0]; r=recs[i]
    print(f'ids {v[0]:3d}..{v[-1]:3d} ({len(v):3d}) state {k[0]} kind {k[1]} action {k[2]} script {k[3]:3d} layer {k[4]:3d} draw {k[5]:2d} first at {g(r,4)},{g(r,8)} size {g(r,0xcc)}x{g(r,0xd0)} | {names.get(i,("",""))[1][:36]}')
