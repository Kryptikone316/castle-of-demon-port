import struct,sys,os,glob,shutil
D=sys.argv[1]
g=lambda n:open(glob.glob(D+'/streams/*_!'+n)[0],'rb').read()
pool=g('_StringPool'); data=g('_StringData')
strs=[b'']; o=0; i=4
while i<len(pool):
    ln,ref=struct.unpack_from('<HH',pool,i); i+=4
    if ln==0 and ref:   # long string
        lo,=struct.unpack_from('<I',pool,i); i+=4; ln=lo
    strs.append(data[o:o+ln]); o+=ln
s=lambda k:strs[k].decode('cp932','replace')
def table(name,widths):
    b=g(name); rec=sum(widths); n=len(b)//rec
    cols=[];off=0
    for w in widths:
        cols.append([int.from_bytes(b[off+r*w:off+(r+1)*w],'little') for r in range(n)]); off+=w*n
    return list(zip(*cols))
comp={s(r[0]):s(r[2]) for r in table('Component',[2,2,2,2,2,2])}
dirs={s(r[0]):(s(r[1]),s(r[2])) for r in table('Directory',[2,2,2])}
def path(d):
    p=[];seen=set()
    while d in dirs and d not in seen:
        seen.add(d); parent,nm=dirs[d]; nm=nm.split(':')[0].split('|')[-1]
        if nm not in ('.','SourceDir') and d!='TARGETDIR': p.append(nm)
        d=parent
    return '/'.join(reversed(p))
for r in table('File',[2,2,2,4,2,2,2,2]):
    key,cn,fn=s(r[0]),s(r[1]),s(r[2]).split('|')[-1]
    rel=os.path.normpath(os.path.join(path(comp.get(cn,'')),fn)).replace('..','_').lstrip('/')
    src=os.path.join(D,'cab',key)
    if not os.path.isfile(src): print('missing',key,rel); continue
    dst=os.path.join(D,'named',rel); os.makedirs(os.path.dirname(dst),exist_ok=True); shutil.copy(src,dst)
    print(f'{os.path.getsize(dst):>9}  {rel}')
