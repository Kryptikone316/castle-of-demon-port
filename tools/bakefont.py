"""bakefont.py <unpacked game folder> [extra UTF-8 text files...] : regenerate src/font_msg.h.
Characters: ASCII, everything in the game's message files, the extra files, and EXTRA below."""
import sys,os,glob,subprocess,tempfile
here=os.path.dirname(os.path.abspath(__file__)); root=os.path.join(here,'..')
FONT=os.environ.get('COD_FONT','/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc'); INDEX=os.environ.get('COD_FONT_INDEX','0')
# the handheld's button names used in the Japanese welcome message, and arrows
EXTRA='ABXYのボタンでジャンプ攻撃ポーズSTARTセーブ←→↑↓！？。、'
# the port's options menu
EXTRA+='オプション言語音楽戻る日本変更決定'
# the port's list under User Stage
EXTRA+='ユーザーステージデモ再構築版のつづきから左右反転版'
chars=set(range(32,127))|{ord(c) for c in EXTRA}
cp932={}
for f in glob.glob(os.path.join(sys.argv[1],'*','msg.txt')):
    for c in open(f,encoding='cp932').read():
        if ord(c)>=128: cp932[int.from_bytes(c.encode('cp932'),'big')]=ord(c); chars.add(ord(c))
# the replaced lines are written into the program as cp932
for c in EXTRA:
    if ord(c)>=128: cp932[int.from_bytes(c.encode('cp932'),'big')]=ord(c)
for f in sys.argv[2:]:
    chars|={ord(c) for c in open(f,encoding='utf-8').read() if ord(c)>=32}
t=tempfile.mkdtemp()
open(t+'/chars','w').write(''.join('%x\n'%c for c in sorted(chars)))
open(t+'/cp932','w').write(''.join('%x %x\n'%(k,v) for k,v in sorted(cp932.items())))
subprocess.check_call(['gcc','-O2','-I'+root+'/src','-o',t+'/bake',here+'/bakefont.c','-lm'])
out=subprocess.check_output([t+'/bake',FONT,INDEX,t+'/chars',t+'/cp932'])
open(root+'/src/font_msg.h','wb').write(out)
