"""ppm2png.py in.ppm out.png"""
import sys,zlib,struct
b=open(sys.argv[1],'rb').read()
_,dims,_,pix=b.split(b'\n',3)
w,h=map(int,dims.split())
raw=b''.join(b'\0'+pix[y*w*3:(y+1)*w*3] for y in range(h))
def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open(sys.argv[2],'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,6))+ch(b'IEND',b''))
