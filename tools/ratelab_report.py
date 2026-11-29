"""ratelab_report.py log.txt : group the rate lab's per-second records."""
import re,sys,collections
rows=[]
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'sec:\s*(\d+)\s+(\d+)\s+(\d+) (plain|smoothed)\s+(\d+) \|\s*(\d+)\s+(\d+) \|\s*([\d.]+) \|\s*([\d.]+)\s+([\d.]+) \|\s*(-?\d+)(.*)',l)
    if m:
        g=m.groups(); rows.append(dict(set=int(g[0]),sec=int(g[1]),rate=int(g[2]),method=g[3],work=int(g[4]),shown=int(g[5]),late=int(g[6]),
            longest=float(g[7]),gmin=float(g[8]),gmax=float(g[9]),busy=int(g[10]),behind='fell behind' in g[11]))
print(len(rows),'seconds in',len({r['set'] for r in rows}),'settings')
def table(rs,title):
    G=collections.defaultdict(list)
    for r in rs: G[(r['rate'],r['work'],r['method'])].append(r)
    print(title); print(' rate work method    secs  shown/s  late%  worst-s  longest ms  busy%  fell-behind secs')
    for k in sorted(G):
        v=G[k]; shown=sum(r['shown'] for r in v); late=sum(r['late'] for r in v)
        print(f" {k[0]:4d} {k[1]:4d} {k[2]:8s} {len(v):5d} {shown/len(v):8.1f} {100*late/shown:6.1f} {max(r['late'] for r in v):8d} {max(r['longest'] for r in v):11.1f} {sum(r['busy'] for r in v)/len(v):6.0f} {sum(r['behind'] for r in v):5d}")
steady=[r for r in rows if r['sec']>1]
table(steady,'-- steady state (first second of each setting left out)')
firsts=[r for r in rows if r['sec']==1]
print('-- first second of each setting, by rate: late pictures / shown')
F=collections.defaultdict(lambda:[0,0])
for r in firsts: F[r['rate']][0]+=r['late']; F[r['rate']][1]+=r['shown']
print('  '+'  '.join(f"{k}: {v[0]}/{v[1]}" for k,v in sorted(F.items())))
if '--sixty' in sys.argv:
    print('-- every 60/s stretch, second by second: late/shown')
    S=collections.defaultdict(list)
    for r in rows:
        if r['rate']==60: S[(r['set'],r['method'],r['work'])].append(f"{r['late']}/{r['shown']}")
    for k,v in sorted(S.items()): print('  setting',k,' '.join(v[:14]),'...' if len(v)>14 else '')
