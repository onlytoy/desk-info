import math,base64,io,json
def previews(d,tmp,zig,face,header,read,encode):
 from PIL import Image,ImageDraw,ImageFont
 import subprocess
 with (tmp/'dial.h').open('w') as dst:
  dst.write('static const int16_t dial[][2]={'+','.join('{%d,%d}'%(round(1000*math.sin(i*math.pi/360)),round(-1000*math.cos(i*math.pi/360))) for i in range(720))+'};\n')
  font=ImageFont.truetype(str(tmp/'Nunito.ttf'),380);font.set_variation_by_axes([900])
  for i,ch in enumerate('0123456789:-'):
   w=32 if i==10 else 80
   mask=Image.new('L',(w*3,414));ImageDraw.Draw(mask).text((w*1.5,343),ch,font=font,fill=255,anchor='ms')
   runs=encode(mask.resize((w,138),Image.Resampling.LANCZOS).tobytes())
   dst.write('static const uint8_t mid%d[]={%s};\n'%(i,','.join(map(str,runs))))
  dst.write('static const struct glyph medium_time[]={'+','.join('{mid%d,sizeof(mid%d),%d}'%(i,i,32 if i==10 else 80) for i in range(12))+'};\n')
 driver='''#include <stdio.h>
#include <string.h>
#define PREVIEW
#define DESK_SINGLE_HOME
#include "station.h"
'''+face.replace('#include "clock_face.h"',header)+'''
#define GET(x) (x)
static int face_id=0,enabled_min=-1,phase=0,station=0,screen_page=0;
enum {CLOCK,FAILED};
static int get_station(int id,struct station_file *f){return 0;}
'''+read(d/'draw.inc').split('static void panel_paint')[0]+'''
static uint8_t canvas[800*480*3];
int main(void){
 struct clock_time t={2026,12,19,22,7};struct home_status st={52,HOME_ON_BATTERY,HOME_WIFI_CONNECTED};
 for(face_id=0;face_id<4;face_id++){
  surface=canvas;rect(0,0,800,480,HOME_BG);
  if(!face_id){clock_draw_home(canvas,&t,"深圳 21°C · 多云",&st,1,0,0);dots();}
  else art_clock(&t,"深圳 21°C · 多云",&st,face_id==3?4:2,0,"22:07",0,"07:30");
  char file[32];sprintf(file,"p%d.raw",face_id);FILE *f=fopen(file,"wb");fwrite(canvas,1,sizeof(canvas),f);fclose(f);
 }
}
'''
 (tmp/'examples.c').write_text(driver,'utf8')
 subprocess.run([zig,'cc','-O1','-I',d,'-I',tmp,'-o','examples.exe','examples.c'],cwd=tmp,check=True)
 subprocess.run([tmp/'examples.exe'],cwd=tmp,check=True)
 cards=[]
 with (tmp/'previews.h').open('w') as dst:
  dst.write('static const uint16_t thumbs[4][15360]={\n')
  for i in range(4):
   b=(tmp/f'p{i}.raw').read_bytes()
   im=Image.frombytes('RGB',(800,480),bytes(bytearray(v for j,v in enumerate(b) if j%3!=2)),'raw','BGR;16')
   im.save(d/f'face{i}.png')
   im.thumbnail((160,96),Image.Resampling.LANCZOS)
   buf=io.BytesIO();im.save(buf,'WEBP',quality=74)
   cards.append('data:image/webp;base64,'+base64.b64encode(buf.getvalue()).decode())
   rgb=[(r>>3)*2048+(g>>2)*32+(b>>3) for r,g,b in im.get_flattened_data()]
   dst.write('{\n'+'\n'.join(','.join(map(str,rgb[i:i+40]))+',' for i in range(0,len(rgb),40))+'},\n')
  dst.write('};\n')
 (tmp/'cards.json').write_text(json.dumps(cards),'ascii')
