from pathlib import Path
import sys,subprocess,runpy,re
from elftools.elf.elffile import ELFFile
d=Path(__file__).resolve().parent
src=d.parent/'clock-card'
tmp=Path(sys.argv[1]).resolve()
zig=Path(sys.argv[2])
def read(p):return p.read_text(encoding='utf8')
def change(a,b):
 global s
 assert a in s,a
 s=s.replace(a,b)
s=read(src/'launcher_clock.c')
change('static int home_button(',read(d/'touch.inc')+'\nstatic int home_button(')
change('    if (event->x >= HOME_WEATHER_LEFT', '''    if(screen_page!=CLOCK || GET(ringing))return hit(event->x,event->y);
    if (event->x >= HOME_WEATHER_LEFT''')
i=s.index('    if (event->y < HOME_BUTTON_TOP')
j=s.index('\n}',i)
s=s[:i]+'    return hit(event->x,event->y);'+s[j:]
change('    const int button = home_button(event);','    if(gesture(event))return 1;\n    const int button = home_button(event);')
change('if (selected == HOME_TOGGLE_COLORS ||','if (selected >= T_HOME) {action(selected);repaint_home();} else if (selected == HOME_TOGGLE_COLORS ||')
change('    changed = update_weather(rtc);','    changed = update_weather(rtc) | changed_panel() | phone_poll();')
change('    load_preferences();','    load_preferences();\n    init_radio();')
change('    if (dialogue && result) return_to_clock = 1;', '    if (dialogue && result){return_to_clock=1;screen_page=CLOCK;picker=0;}')
change('clock_draw_home(', 'panel_paint(')
change('static void repaint_home(void)',read(d/'media.inc')+'\n'+read(d/'draw.inc')+'\nstatic void repaint_home(void)')
change('char value[3];','char value[8];')
i=s.index('    return size == 2',s.index('static int load_choice'))
s=s[:i]+'    return parse_pref(value,size,count);'+s[s.index('\n}',i):]
i=s.index('    const char value[]',s.index('static int save_choice'))
s=s[:i]+'''    char value[8];int length=0;
    if(index>=100)value[length++]='0'+index/100;
    if(index>=10)value[length++]='0'+(index/10)%10;
    value[length++]='0'+index%10;
    value[length++]='\\n';
    const int size=write(fd,value,length);
'''+s[s.index('    const int closed',i):]
change('size == sizeof(value)','size == length')
change('current_weather[32]','current_weather[64]')
change('            const enum home_picker next','            region=-1;region_page=0;\n            const enum home_picker next')
i=s.index('    if (picker == HOME_PICKER_CITIES) {',s.index('static int home_button'))
s=s[:i]+'    if (picker==HOME_PICKER_CITIES)return region_hit(event->x,event->y);'+s[s.index('\n    }',i)+6:]
i=s.index('        } else if (selected >= HOME_FIRST_CITY)')
s=s[:i]+s[s.index('        } else if (selected >= HOME_FIRST_SWATCH)',i):]
i=s.index('    if(screen_page!=CLOCK || GET(ringing))return hit',s.index('static int home_button'))
s=s[:i]+'    return hit(event->x,event->y);'+s[s.index('\n}',i):]
face=read(src/'clock_face.c').replace('    fill_region(pixels, 590, 40, 765, 75, HOME_BG);','')
face=face[:face.index('static void draw_city_picker')]+read(d/'city.inc')+face[face.index('\nvoid clock_draw_home'):]
face=face.replace('char city[32]','char city[64]').replace('draw_text(pixels, clock_status, city, 44, 44, 74, HOME_SECONDARY);','home_city(pixels,city_name,city);')
header=read(src/'clock_face.h').replace('HOME_PICKER_CITIES };','HOME_PICKER_CITIES, HOME_FORECAST };').replace('../../weather_cities.h','national.h')
combined=(face+'\n'+s).replace('#include "clock_face.h"',header)
(tmp/'trial.c').write_text(combined,encoding='utf8')
m=runpy.run_path(str(src/'build.py'))
g=m['write_atlas']
extra=''.join(re.findall(r'"([^"\n]*[\u4e00-\u9fff][^"\n]*)"',read(d/'draw.inc')+read(d/'faces.inc')))+':.CNRFM，/htp'
g.__globals__['WEATHER_GLYPHS']=''.join(dict.fromkeys(m['WEATHER_GLYPHS']+extra))
resource=Path(sys.argv[3])
g(tmp/'clock_glyphs.h',tmp/'Nunito.ttf',True,resource)
with (tmp/'clock_glyphs.h').open('a',encoding='ascii') as dst:
 from PIL import Image,ImageDraw,ImageFont
 letters=g.__globals__['WEATHER_GLYPHS']
 main=ImageFont.truetype(str(tmp/'Nunito.ttf'),147);main.set_variation_by_axes([900])
 cn=ImageFont.truetype(str(resource/'gb2312.ttf'),144)
 widths=[]
 for i,ch in enumerate(letters):
  w=49 if ord(ch)>255 else 15 if ch==':' else 30
  mask=Image.new('L',(w*3,186));ImageDraw.Draw(mask).text((w*1.5,148),ch,font=cn if ord(ch)>255 else main,fill=255,anchor='ms')
  vals=m['encode_runs'](mask.resize((w,62),Image.Resampling.LANCZOS).tobytes())
  widths.append(w)
  dst.write('static const uint8_t tt%d[]={%s};\n'%(i,','.join(map(str,vals))))
 dst.write('static const struct glyph clock_title[]={'+','.join('{tt%d,sizeof(tt%d),%d}'%(i,i,w) for i,w in enumerate(widths))+'};\n')
assert len(letters)<256
chars=sorted(set(re.findall('[\u4e00-\u9fff]',read(d/'national.h')+read(d/'city.inc'))))
cn=ImageFont.truetype(str(resource/'gb2312.ttf'),63)
with (tmp/'city_glyphs.h').open('w',encoding='ascii') as dst:
 for i,ch in enumerate(chars):
  mask=Image.new('L',(66,78));ImageDraw.Draw(mask).text((33,39),ch,font=cn,fill=255,anchor='mm')
  vals=m['encode_runs'](mask.resize((22,26),Image.Resampling.LANCZOS).tobytes())
  assert mask.getbbox(),ch
  dst.write('static const uint8_t cg%d[]={%s};\n'%(i,','.join(map(str,vals))))
 dst.write('static const struct glyph city_font[]={'+','.join('{cg%d,sizeof(cg%d),22}'%(i,i) for i in range(len(chars)))+'};\n')
 dst.write('static const uint16_t city_codes[]={'+','.join(str(ord(x)) for x in chars)+'};\n')
from previews import previews
previews(d,tmp,zig,face,header,read,m['encode_runs'])
print(len(chars),len(letters),'glyph counts')
subprocess.run([zig,'cc','-target','arm-linux-gnueabi','-mcpu=cortex_a5','-marm','-O2','-shared','-nostdlib','-fPIC','-fvisibility=hidden','-ffreestanding','-fno-builtin','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-DDESK_SINGLE_HOME','-I',str(tmp),'-I',str(src),'-I',str(d),'-o',str(d/'mobile.so'),str(tmp/'trial.c'),'-Wl,--hash-style=sysv','-s'],check=True)
with (d/'mobile.so').open('rb') as f:
 print('ARM imports:',[s.name for s in ELFFile(f).get_section_by_name('.dynsym').iter_symbols() if s['st_shndx']=='SHN_UNDEF'])
print((d/'mobile.so').stat().st_size)

import gzip
(d/'mobile.gz').write_bytes(gzip.compress((d/'mobile.so').read_bytes(),mtime=0))
print((d/'mobile.gz').stat().st_size)
