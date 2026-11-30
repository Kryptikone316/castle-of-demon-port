"""bakemenu.py : regenerate src/font_menu.h, the letters of the translated title and pause menus.
The characters are ASCII and every one written between quotation marks in src/languages.h.
Fonts (COD_FONT_SANS, COD_FONT_SERIF: DejaVu Condensed Bold; COD_FONT: the Noto Sans CJK
Bold collection, Japanese cut first and the simplified Chinese third)."""
import os,re,subprocess,tempfile
here=os.path.dirname(os.path.abspath(__file__)); root=os.path.join(here,'..')
env=os.environ.get
SANS=env('COD_FONT_SANS','/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf')
SERIF=env('COD_FONT_SERIF','/usr/share/fonts/truetype/dejavu/DejaVuSerifCondensed-Bold.ttf')
CJK=env('COD_FONT','/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc')
said=''.join(re.findall(r'"([^"\n]*)"',open(root+'/src/languages.h',encoding='utf-8').read()))
chars=sorted(set(range(32,127))|{ord(c) for c in said})
t=tempfile.mkdtemp()
open(t+'/chars','w').write(''.join('%x\n'%c for c in chars))
# "file index cap|em size xscale tracking", in threes: alphabets, Japanese, Chinese
faces=[
 # the title's lines: capitals 35 high, narrow and spaced like the game's
 f'{SANS} 0 cap 35 0.84 4', f'{CJK} 0 em 37 0.92 3', f'{CJK} 2 em 37 0.92 3',
 # the pause menu's lines: capitals 13 high
 f'{SANS} 0 cap 13 0.77 0', f'{CJK} 0 em 15 1.0 0', f'{CJK} 2 em 15 1.0 0',
 # its heading: a serif, capitals 14 high
 f'{SERIF} 0 cap 14 1.0 0', f'{CJK} 0 em 16 1.0 0', f'{CJK} 2 em 16 1.0 0',
]
subprocess.check_call(['gcc','-O2','-I'+root+'/src','-o',t+'/bake',here+'/bakemenu.c','-lm'])
out=subprocess.check_output([t+'/bake',t+'/chars']+faces)
open(root+'/src/font_menu.h','wb').write(out)
