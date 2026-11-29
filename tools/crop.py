"""crop.py out.png x y w h scale in1.png|ppm [in2...] : the same region of several pictures, side by side, enlarged.
PNG inputs of 800x600 (Wine captures) are offset to the game window at 80,73."""
import sys,zlib,struct
def read(p):
    b=open(p,'rb').read()
    if b[:2]==b'P6':
        _,d,_,pix=b.split(b'\n',3); w,h=map(int,d.split()); return w,h,[pix[y*w*3:(y+1)*w*3] for y in range(h)]
    i=8; idat=b''
    while i<len(b):
        n,t=struct.unpack_from('>I4s',b,i); d=b[i+8:i+8+n]; i+=12+n
        if t==b'IHDR': w,h,depth,ct=struct.unpack('>IIBB',d[:10]); assert depth==8 and ct==2
        if t==b'IDAT': idat+=d
    raw=zlib.decompress(idat); rows=[]; prev=bytearray(w*3); p=0
    for y in range(h):
        f=raw[p]; line=bytearray(raw[p+1:p+1+w*3]); p+=1+w*3
        for k in range(w*3):
            a=line[k-3] if k>=3 else 0; u=prev[k]; c=prev[k-3] if k>=3 else 0
            if f==1: line[k]=(line[k]+a)&255
            elif f==2: line[k]=(line[k]+u)&255
            elif f==3: line[k]=(line[k]+(a+u)//2)&255
            elif f==4:
                q=a+u-c; pa,pb,pc=abs(q-a),abs(q-u),abs(q-c); line[k]=(line[k]+(a if pa<=pb and pa<=pc else u if pb<=pc else c))&255
        prev=line; rows.append(bytes(line))
    return w,h,rows
out=sys.argv[1]; x,y,cw,ch,s=map(int,sys.argv[2:7]); tiles=[]
for p in sys.argv[7:]:
    w,h,rows=read(p); ox,oy=(80,73) if w==800 else (0,0)
    tiles.append([b''.join(rows[oy+y+j][(ox+x+i)*3:(ox+x+i)*3+3]*s for i in range(cw)) for j in range(ch)])
gap=bytes([255,0,255])*s*2
lines=[gap.join(t[j] for t in tiles) for j in range(ch) for _ in range(s)]
W=len(lines[0])//3; raw=b''.join(b'\0'+l for l in lines)
def c(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open(out,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',W,len(lines),8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))
