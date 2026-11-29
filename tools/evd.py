"""Decode .evd: u32 (size+1), then bytes where '00 N' means N zero bytes and any other byte is itself."""
import struct,sys
def decode(b):
    n=struct.unpack('<I',b[:4])[0]-1
    out=bytearray(); i=4
    while i<len(b):
        c=b[i]
        if c==0 and i+1<len(b): out+=bytes(b[i+1]); i+=2
        else: out.append(c); i+=1
    return bytes(out),n
if __name__=='__main__':
    for f in sys.argv[1:]:
        o,n=decode(open(f,'rb').read())
        t=open(f[:-3]+'evt','rb').read()
        first=next((k for k,(a,c) in enumerate(zip(o,t)) if a!=c),None)
        print(f"{f}: header {n}, decoded {len(o)}, evt {len(t)}, first difference {first}, differing bytes {sum(a!=c for a,c in zip(o,t))}")
