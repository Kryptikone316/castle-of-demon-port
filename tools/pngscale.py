"""Is an indexed/8-bit PNG just 2x-doubled art? Counts 2x2 blocks (best of 4 alignments) that are uniform,
ignoring completely flat areas (4x4 neighbourhoods of one colour), which would pass either way."""
import zlib,struct,sys
def load(p):
    b=open(p,'rb').read(); i=8; idat=b''
    while i<len(b):
        n,t=struct.unpack_from('>I4s',b,i); d=b[i+8:i+8+n]; i+=12+n
        if t==b'IHDR': w,h,depth,ct,_,_,inter=struct.unpack('>IIBBBBB',d)
        if t==b'IDAT': idat+=d
    assert depth==8 and ct in (0,3), (depth,ct)
    raw=zlib.decompress(idat); img=[bytearray(w) for _ in range(h)]; pos=0
    passes=[(0,0,1,1)] if not inter else [(0,0,8,8),(4,0,8,8),(0,4,4,8),(2,0,4,4),(0,2,2,4),(1,0,2,2),(0,1,1,2)]
    for x0,y0,dx,dy in passes:
        pw=(w-x0+dx-1)//dx; ph=(h-y0+dy-1)//dy
        if not pw or not ph: continue
        prev=bytearray(pw)
        for r in range(ph):
            f=raw[pos]; line=bytearray(raw[pos+1:pos+1+pw]); pos+=1+pw
            for k in range(pw):
                a=line[k-1] if k else 0; u=prev[k]; c=prev[k-1] if k else 0
                if f==1: line[k]=(line[k]+a)&255
                elif f==2: line[k]=(line[k]+u)&255
                elif f==3: line[k]=(line[k]+(a+u)//2)&255
                elif f==4:
                    q=a+u-c; pa,pb,pc=abs(q-a),abs(q-u),abs(q-c)
                    line[k]=(line[k]+(a if pa<=pb and pa<=pc else u if pb<=pc else c))&255
            prev=line
            for k in range(pw): img[y0+r*dy][x0+k*dx]=line[k]
    return w,h,img
for p in sys.argv[1:]:
    w,h,img=load(p); best=(0,0,0,None)
    for ox in (0,1):
        for oy in (0,1):
            tot=uni=0
            for y in range(oy,h-1,2):
                for x in range(ox,w-1,2):
                    x0=min(max(x-1,0),w-4); y0=min(max(y-1,0),h-4)
                    if len({img[y0+j][x0+i] for j in range(4) for i in range(4)})==1: continue
                    tot+=1; uni+= img[y][x]==img[y][x+1]==img[y+1][x]==img[y+1][x+1]
            r=uni/tot if tot else 0
            if r>=best[0]: best=(r,uni,tot,(ox,oy))
    print(f'{p:24s} {w}x{h}: {100*best[0]:5.1f}% of {best[2]} detailed 2x2 blocks are one colour')
