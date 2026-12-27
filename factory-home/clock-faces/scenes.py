"""Offline vector assets. Only the row runs are shipped to the device."""
from pathlib import Path
from math import *
from random import Random
import sys,io,struct,resvg_py
from PIL import Image
d=Path(__file__).parent
tmp=Path(sys.argv[1])
def grad(name,colors,rad=None,diag=False):
 tag='radialGradient' if rad else 'linearGradient'
 pos=('cx="%s%%" cy="%s%%" r="%s%%"'%rad if rad else 'x1="0%%" x2="%d%%" y1="0%%" y2="100%%"'%(100 if diag else 0))
 return f'<{tag} id="{name}" {pos}>'+''.join(f'<stop offset="{i/(len(colors)-1)}" stop-color="#{col}"/>' for i,col in enumerate(colors))+f'</{tag}>'
def scene(body,defs):
 return '<svg xmlns="http://www.w3.org/2000/svg" width="800" height="480"><defs>'+defs+'</defs>'+body+'</svg>'
def star(x,y,r):
 return f'<path transform="translate({x} {y}) scale({r/12})" fill="#fff1a4" d="M0 -16 Q2 -2 13 0 Q2 2 0 16 Q-2 2 -13 0 Q-2 -2 0 -16Z"/>'
def space():
 defs=grad('night',['061849','1132a0','195adb'])+grad('moon',['f9f6ff','b9ccff','7d81dc','5151b0'],(35,7,65))+grad('shell',['ffffff','f3fbff','a7d6ff','5087d8'],(32,17,85))+grad('rubber',['70f7ff','17bbff','2264e5','0b36a0'],(30,20,85))+grad('glass',['3b5595','142959','040e33'],(29,4,88))+grad('peach',['fff4b3','ffbc5c','f3716b','ac4169'],(30,15,88))+grad('ear',['72ffff','37d6fe','009ce6'],diag=True)
 a='<rect width="800" height="480" fill="url(#night)"/>'
 rng=Random(102)
 for _ in range(145):
  x,y=rng.randrange(800),rng.randrange(480)
  a+=f'<circle cx="{x}" cy="{y}" r="{rng.choice([.7,1,1.4,1.8])}" opacity="{rng.uniform(.15,.7)}" fill="white"/>'
 for x,y,r in [(42,93,6),(246,49,5),(398,233,9),(451,138,7),(767,265,9),(412,334,12),(692,90,6),(338,418,5),(213,420,9),(52,332,8),(551,92,4),(398,54,4)]:
  a+=star(x,y,r)
 a+='''
 <g transform="translate(471 72) rotate(-24)">
 <ellipse rx="59" ry="11" stroke="#fda48c" stroke-width="6" fill="none"/>
 <circle r="32" fill="url(#peach)"/>
 <path d="M-59 0 A59 11 0 0 0 59 0" fill="none" stroke="#fff1b9" stroke-width="6"/>
 <path d="M-18 -21 Q-7 -29 4 -25" fill="none" stroke="white" opacity=".65" stroke-width="4" stroke-linecap="round"/></g>
 <g transform="translate(748 605) rotate(-15)">
 <ellipse rx="435" ry="237" fill="url(#moon)" stroke="#b9eaff" stroke-width="5"/>
 <g fill="#8c90de" stroke="#e8e7ff" stroke-width="4">
 <ellipse cx="-268" cy="-165" rx="34" ry="10"/><ellipse cx="26" cy="-177" rx="47" ry="16"/>
 <ellipse cx="67" cy="-214" rx="19" ry="5"/><ellipse cx="-62" cy="-131" rx="26" ry="10"/>
 <ellipse cx="-194" cy="-129" rx="15" ry="7"/><ellipse cx="-315" cy="-103" rx="45" ry="16"/></g></g>
 <ellipse cx="626" cy="385" rx="114" ry="24" fill="#203198" opacity=".32" transform="rotate(-12 626 385)"/>
 <g stroke-linejoin="round" stroke-linecap="round">
 <path d="M567 296 Q511 321 480 267" fill="none" stroke="#4599f7" stroke-width="34"/>
 <path d="M566 292 Q511 318 480 263" fill="none" stroke="url(#shell)" stroke-width="30"/>
 <g transform="translate(478 261) rotate(-30)">
 <rect x="-19" y="-8" width="38" height="22" fill="url(#rubber)" rx="9"/>
 <path d="M-15 -5 Q-25 -14 -25 -34 Q-25 -44 -16 -40 L-12 -26 L-12 -48 Q-9 -58 -2 -50 L0 -30 L5 -51 Q13 -58 16 -47 L12 -26 L21 -38 Q32 -39 29 -29 L19 -10 Q13 -3 7 -3Z" fill="url(#shell)"/></g>
 <path d="M641 286 Q690 301 708 337" stroke="#198fe5" stroke-width="34" fill="none"/>
 <path d="M648 289 Q683 301 702 334" stroke="url(#shell)" stroke-width="30" fill="none"/>
 <ellipse cx="712" cy="343" rx="28" ry="17" fill="url(#shell)" transform="rotate(13 712 343)"/>
 <path d="M557 269 Q600 251 639 263 C668 293 683 348 642 366 Q588 391 552 352 Q529 324 557 269" fill="url(#shell)"/>
 <circle cx="588" cy="320" r="18" fill="#337dda"/><circle cx="588" cy="318" r="13" fill="#42efff"/><circle cx="584" cy="314" r="6" fill="#dfffff"/>
 <g transform="translate(530 366) rotate(-30)">
 <ellipse cy="-4" rx="31" ry="42" fill="url(#shell)"/>
 <ellipse cy="4" rx="26" ry="35" fill="url(#rubber)"/><ellipse cy="6" rx="19" ry="26" fill="#9cefff"/></g>
 <g transform="translate(608 372) rotate(-23)">
 <ellipse cx="9" cy="-4" rx="38" ry="45" fill="url(#shell)"/>
 <ellipse cy="3" rx="31" ry="40" fill="url(#rubber)"/><ellipse cy="4" rx="23" ry="31" fill="#a4efff"/></g>
 <g transform="translate(607 201) rotate(8)">
 <path d="M48 -71 L64 -114" stroke="#68e7ff" stroke-width="9"/>
 <circle cx="65" cy="-116" r="15" fill="url(#rubber)"/><circle cx="61" cy="-121" r="5" fill="white"/>
 <ellipse cx="-119" rx="24" ry="45" fill="url(#rubber)"/>
 <rect x="-124" y="-91" width="245" height="182" rx="85" fill="url(#shell)" stroke="#b8eaff" stroke-width="3"/>
 <rect x="-116" y="-68" width="207" height="142" rx="66" fill="#569cda"/>
 <rect x="-113" y="-67" width="201" height="137" rx="63" fill="url(#glass)"/>
 <path d="M-94 -28 Q-77 -61 -36 -57" fill="none" stroke="#9ccfff" opacity=".55" stroke-width="6"/>
 <path d="M-78 4 Q-63 -29 -46 4 M13 4 Q30 -29 47 4" fill="none" stroke="#1093fa" stroke-width="18" opacity=".5"/>
 <path d="M-78 4 Q-63 -29 -46 4 M13 4 Q30 -29 47 4" fill="none" stroke="#59ffff" stroke-width="10"/>
 <path d="M-30 22 Q-16 42 -2 22" fill="none" stroke="#6bffff" stroke-width="6"/>
 <path d="M-82 20 l-4 7 m13 -7 l-4 7 m13 -7 l-4 7 M42 20 l-4 7 m13 -7 l-4 7 m13 -7 l-4 7" stroke="#ff91ab" stroke-width="5"/>
 <ellipse cx="117" cy="4" rx="29" ry="49" fill="url(#ear)"/><ellipse cx="124" cy="3" rx="23" ry="40" fill="url(#rubber)"/>
 <path d="M108 -33 Q101 -82 39 -91" stroke="#49deff" stroke-width="7" fill="none"/></g></g>'''
 return scene(a,defs)

def lake():
 defs=grad('sky',['69afb6','ffe5b6','ffaf78'])+grad('lake',['ffbd94','5aa7ac','144b5b','0a283d'])+grad('haze',['4095a2','99c3b8'])
 a='''<rect width="800" height="480" fill="url(#sky)"/>
 <circle cx="420" cy="179" r="60" fill="#ffdf99" opacity=".53"/>
 <circle cx="420" cy="179" r="47" fill="#fff7d3"/>
 <path d="M0 240 L352 213 L395 230 L471 192 L528 211 L653 138 L800 115 V323 H0Z" fill="#e8a176"/>
 <path d="M0 252 Q99 214 256 253 L355 218 L407 240 L459 225 L555 262 L800 130 V324 H0" fill="url(#haze)"/>
 <path d="M800 91 L742 133 L703 138 L665 165 L610 172 L541 223 L498 237 L443 277 L298 309 H800" fill="#277182"/>
 <path d="M0 148 Q110 230 271 224 Q332 231 402 270 L508 298 H0" fill="#1a6075"/>
 <path d="M800 166 Q710 189 652 226 Q582 233 541 276 L420 299 H800" fill="#124457"/>
 <rect y="295" width="800" height="185" fill="url(#lake)"/>
 <path d="M0 208 L285 259 L329 282 L385 296 L341 302 H0 M800 235 L666 267 L625 288 L525 300 L617 306 L800 310Z" fill="#0b3042"/>
 <path d="M329 93 Q341 87 351 99 Q354 87 370 86 M393 60 Q400 59 405 66 Q409 58 416 58 M380 112 Q387 111 393 118 Q397 111 404 111" fill="none" stroke="#1d4e61" stroke-width="3" stroke-linecap="round"/>'''
 rng=Random(518)
 for j in range(64):
  x,y=rng.gauss(420,22),rng.uniform(298,393)
  a+=f'<path d="M{x} {y}h{rng.uniform(2,31)}" stroke="#fff4bc" stroke-width="{rng.uniform(1,3)}" opacity="{(400-y)/130}"/>'
 for i in range(60):
  x=rng.randint(0,800);y=rng.randint(311,431)
  a+=f'<path d="M{x} {y}h{rng.randint(6,67)}" stroke="#f1fafd" opacity=".15"/>'
 a+='''<g transform="translate(441 326)">
 <path fill="#0c3142" d="M-39 -1 Q-20 3 34 -1 L22 6 L-25 6Z"/>
 <path d="M0 -3V-69" stroke="#0c3142" stroke-width="2"/>
 <path d="M-3 -66 Q-5 -22 -31 -5 L-3 -6Z" fill="#fff5ce"/><path d="M3 -53 L26 -7 L3 -8Z" fill="#ff9555"/></g>'''
 for x,y,k in [(3,318,1.5),(35,326,1.1),(58,345,.9),(784,350,1.8),(750,347,1.15),(732,348,.65),(690,346,.44),(715,348,.8)]:
  a+=f'<path transform="translate({x} {y}) scale({k})" d="M0 -117 L-12 -75 L-6 -79 L-19 -53 L-10 -56 L-25 -29 L-14 -33 L-33 -3 L-3 -10 L-2 9 H2 L3 -10 L33 -3 L14 -33 L25 -29 L10 -56 L19 -53 L6 -79 L12 -75Z" fill="#0a3142"/>'
 # A printed dial with fine subdivisions.
 a+='<circle cx="191" cy="184" r="154" fill="#0b3447" opacity=".27"/><circle cx="191" cy="179" r="151" fill="#fdf1ce" stroke="#0e424f" stroke-width="7"/><circle cx="191" cy="179" r="138" fill="none" stroke="#d8c5a3"/>'
 for i in range(60):
  a+=f'<path transform="translate(191 179) rotate({6*i})" d="M0 -130v{16 if not i%5 else 6}" stroke="{("#ed6943" if not i%15 else "#154552")}" stroke-width="{6 if not i%5 else 2}" stroke-linecap="round"/>'
 return scene(a,defs)
def render(name,svg):
 (d/(name+'.svg')).write_text(svg,'utf8')
 data=resvg_py.svg_to_bytes(svg_string=svg,skip_system_fonts=True)
 (tmp/(name+'.png')).write_bytes(data)
 im=Image.open(io.BytesIO(data))
 rgb=[(r>>3)*2048+(g>>2)*32+(b>>3) for r,g,b,*_ in im.get_flattened_data()]
 out=[]
 # Pack repeating pixels as (count,color), literals as consecutive negative-length runs.
 i=0
 while i<len(rgb):
  j=i+1
  while j<len(rgb) and rgb[j]==rgb[i] and j-i<32767:j+=1
  if j-i>=3:
   out.extend([j-i,rgb[i]]);i=j
  else:
   j=i+1
   while j<len(rgb) and j-i<32767 and not(j+2<len(rgb) and rgb[j]==rgb[j+1]==rgb[j+2]):j+=1
   out.extend([32768+j-i,*rgb[i:j]]);i=j
 print(name,len(out)*2)
 return 'static const uint16_t '+name+'_runs[]={\n'+'\n'.join(','.join(map(str,out[i:i+40]))+',' for i in range(0,len(out),40))+'};\n'
(tmp/'art.h').write_text(render('space',space())+render('lake',lake()),'ascii')
