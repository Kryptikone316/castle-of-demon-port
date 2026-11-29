import sys,re,html,os,glob
src,out=sys.argv[1],sys.argv[2]
os.makedirs(out,exist_ok=True)
for f in sorted(glob.glob(src+'/**/*.htm*',recursive=True)):
    b=open(f,'rb').read()
    for enc in ('utf-8','cp932'):
        try: s=b.decode(enc); break
        except: s=None
    if s is None: s=b.decode('cp932','replace')
    s=re.sub(r'(?is)<(script|style).*?</\1>','',s)
    s=re.sub(r'(?i)<br[^>]*>|</(p|tr|li|div|h\d|table|dt|dd)>','\n',s)
    s=re.sub(r'(?i)</t[dh]>',' | ',s)
    s=html.unescape(re.sub(r'<[^>]+>','',s))
    t='\n'.join(l.strip() for l in s.splitlines() if l.strip())
    open(os.path.join(out,os.path.basename(f).rsplit('.',1)[0]+'.txt'),'w').write(t+'\n')
