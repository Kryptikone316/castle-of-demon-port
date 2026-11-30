"""bakefont.py <unpacked game folder> [translation files...] : regenerate src/font_msg.h.
Characters: ASCII, the whole of the alphabets the port's European languages use (so a
translation can be corrected without baking again), everything in the game's message files,
the files given and src/languages.h, and EXTRA below. Chinese forms come from files named
*.zh_CN.txt and from the part of languages.h marked for them. Polish and Turkish are drawn
from a second font (COD_FONT_LATIN), as the first lacks some of their letters."""
import sys,os,re,glob,subprocess,tempfile
here=os.path.dirname(os.path.abspath(__file__)); root=os.path.join(here,'..')
FONT=os.environ.get('COD_FONT','/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc')
INDEX=os.environ.get('COD_FONT_INDEX','0'); ZH_INDEX=os.environ.get('COD_FONT_INDEX_ZH','2')
# the Japanese welcome message's replaced lines (message.c), and arrows
EXTRA='ABXYのボタンでジャンプ攻撃ポーズSTARTセーブロードはタイトル画面で「つづきから」←→↑↓！？。、'
# Latin with its accents (to U+017F), Russian, and the usual marks
RANGES=[(32,127),(0xa0,0x180),(0x401,0x402),(0x410,0x450),(0x451,0x452),(0x2013,0x2015),(0x2018,0x201b),
        (0x201c,0x201f),(0x2026,0x2027),(0x2116,0x2117)]
read=lambda f: open(f,encoding='utf-8').read()
chars={c for a,b in RANGES for c in range(a,b)}|{ord(c) for c in EXTRA}
cp932={}
for f in glob.glob(os.path.join(sys.argv[1],'*','msg.txt')):
    for c in open(f,encoding='cp932').read():
        if ord(c)>=128: cp932[int.from_bytes(c.encode('cp932'),'big')]=ord(c); chars.add(ord(c))
# the replaced lines are written into the program as cp932
for c in EXTRA:
    if ord(c)>=128: cp932[int.from_bytes(c.encode('cp932'),'big')]=ord(c)
table=read(root+'/src/languages.h')
chinese=re.search(r'/\* Chinese forms \*/(.*?)/\* end of Chinese forms \*/',table,re.S).group(1)
# only what is written between quotation marks: not the comments
said=lambda s: ''.join(re.findall(r'"([^"\n]*)"',s))
chars|={ord(c) for c in said(table)}
for f in sys.argv[2:]:
    chars|={ord(c) for c in read(f) if ord(c)>=32}
    if f.endswith('.zh_CN.txt'): chinese+='"%s"'%read(f).replace('\n','').replace('"','')
zh={ord(c) for c in said(chinese) if ord(c)>=0x2e80}
LATIN=os.environ.get('COD_FONT_LATIN','/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf')
latin={c for c in chars if c<0x180 or 0x2013<=c<=0x2026}
t=tempfile.mkdtemp()
open(t+'/chars','w').write(''.join('%x\n'%c for c in sorted(chars)))
open(t+'/zh','w').write(''.join('%x\n'%c for c in sorted(zh)))
open(t+'/latin','w').write(''.join('%x\n'%c for c in sorted(latin)))
open(t+'/cp932','w').write(''.join('%x %x\n'%(k,v) for k,v in sorted(cp932.items())))
subprocess.check_call(['gcc','-O2','-I'+root+'/src','-o',t+'/bake',here+'/bakefont.c','-lm'])
out=subprocess.check_output([t+'/bake',FONT,INDEX,t+'/chars',t+'/cp932',ZH_INDEX,t+'/zh',LATIN,t+'/latin'])
open(root+'/src/font_msg.h','wb').write(out)
