#include "art.h"
#include "lunar.h"
#include "dial.h"
#include "forecast.h"
#define PAPER 0xffde
#define OCEAN 0x098a
#define SKY 0x6fdf
#define PEACH 0xfca9
static void backdrop(const uint16_t *p){
 uint8_t *b=surface;
 while(b<surface+800*480*3){
  unsigned count=*p++,lit=count>>15;count&=32767;
  while(count--){store_pixel(b,*p,255);b+=3;p+=lit;}
  p+=!lit;
 }
 store_pixel(surface,0x5ce1,0);
}
static void calendar(const struct clock_time *t,char *date,char *lunar){
 static const char *days[]={"日","一","二","三","四","五","六"};
 static const int offsets[]={0,3,2,5,0,3,5,1,4,6,2,4};
 static const int month[]={31,28,31,30,31,30,31,31,30,31,30,31};
 static const char *mn[]={"","正","二","三","四","五","六","七","八","九","十","冬","腊"};
 static const char *digits[]={"十","一","二","三","四","五","六","七","八","九"};
 *lunar=*date=0;
 if(!clock_time_valid(t))return;
 int y=t->year-(t->month<3),week=(y+y/4-y/100+y/400+offsets[t->month-1]+t->day)%7;
 snprintf(date,48,"%d月%d日  星期%s",t->month,t->day,days[week]);
 if(t->year<2020||t->year>2049)return;
 int stamp=t->year*10000+t->month*100+t->day,i=0;
 while(lunations[i+1].start<=stamp)i++;
 int start=lunations[i].start,n=lunations[i].month,sm=start/100%100,day=t->day-start%100+1;
 if(sm!=t->month)day+=month[sm-1]+(sm==2&&t->year%4==0);
 if(day<1||day>30)return;
 snprintf(lunar,48,"农历  %s%s月%s%s",n>16?"闰":"",mn[n%16],day<=10?"初":day<20?"十":day==20?"二":day==30?"三":"廿",digits[day%10]);
}
static const char *conditions(int v){
 if(v==0)return "晴";if(v<=2)return "多云";if(v==3)return "阴";
 if(v==45||v==48)return "雾";if(v>=51&&v<=57)return "毛毛雨";
 if(v>=61&&v<=67)return "雨";if(v>=71&&v<=77)return "雪";
 if(v>=80&&v<=82)return "阵雨";if(v>=85&&v<=86)return "阵雪";
 return v>=95?"雷雨":"未知";
}
static void weather_mark(int x,int y,const char *s){
 int sun=!strcmp(s,"晴"),rain=strstr(s,"雨")!=0,snow=strstr(s,"雪")!=0;
 if(sun||!strcmp(s,"多云")){
  int a=x+(sun?0:7),b=y-(sun?0:6),r=sun?12:10;
  ball(a,b,r,0xfe8a);
  for(int i=0;i<8;i++){
   int dx=dial[i*90][0],dy=dial[i*90][1];
   line(a+dx*(r+4)/1000,b+dy*(r+4)/1000,a+dx*(r+8)/1000,b+dy*(r+8)/1000,2,0xff71);
  }
 }
 if(sun)return;
 y-=rain||snow?5:0;
 ball(x,y-3,12,PAPER);ball(x-11,y+2,8,PAPER);ball(x+10,y+2,9,PAPER);rect(x-11,y,21,10,PAPER);
 if(rain||snow)for(int k=-1;k<=1;k++){
  if(rain)line(x+k*10+1,y+15,x+k*10-2,y+21,2,SKY);
  else ball(x+k*10,y+17,3,PAPER);
 }
}
static void weather_chip(int x,int y,int city,const char *weather,unsigned bg){
 const char *name=weather_cities[city<0?0:city].name;
 char tmp[16]="--";
 const char *desc="更新中";
 if(weather&&weather_is_for_city(weather,name)){
  const char *p=weather;while(*p!=' ')p++;p++;
  int i=0;while(*p&&*p!=' '&&i<15)tmp[i++]=*p++;tmp[i]=0;
  if(strstr(p," · "))desc=strstr(p," · ")+4;
 }
 box(x,y,362,66,28,bg);weather_mark(x+37,y+33,desc);
 label(tmp,x+60,x+159,y+14,PAPER,1);
 int end=city_label(surface,name,x+168,x+168,y+20,PAPER);
 if(end<=x+243)label(desc,end+12,end+12,y+20,SKY,0);
 arrow(x+343,y+32,-9,SKY);
}
static void smaller_time(const char *stamp,int x,int y,int col){
 for(int i=0;i<5;i++){
  int k=i==2?10:stamp[i]-'0';if(k<0||k>10)k=11;
  const struct glyph *g=medium_time+k;
  draw_glyph(surface,x+2,y+3,g,0x11ab);
  draw_glyph(surface,x,y,g,i==2?SKY:col);x+=g->width;
 }
}
static void now_bar(int x,int y,int on,const char *when,unsigned bg){
 if(!on&&GET(enabled_min)<0)return;
 box(x,y,260,52,24,bg);
 if(on){
  for(int i=0;i<5;i++){int h=i==2?11:i%2?8:4;rect(x+19+i*6,y+26-h,3,2*h,SKY);}
  if(GET(phase)==FAILED)label("连接失败",x+48,x+251,y+12,PAPER,0);
  else station_title(station,x+48,x+251,y+12,PAPER,0);
 }else{
  label("闹钟",x+17,x+125,y+12,GOLD,0);label(when,x+125,x+232,y+8,PAPER,1);
 }
}
static void art_status(const struct home_status *status,int bg){
 if(bg)box(584,35,184,44,21,bg);
 draw_home_status(surface,status);
}
static void art_clock(const struct clock_time *t,const char *weather,const struct home_status *status,int color_index,int city,const char *stamp,int on,const char *when){
 char date[48],lunar[48];calendar(t,date,lunar);
 unsigned col=home_colors[color_index];
 if(face_id==1){
  backdrop(space_runs);art_status(status,0);
  smaller_time(stamp,39,66,col);
  label(date,52,52,201,PAPER,2);label(lunar,53,53,253,0xafdf,1);
  weather_chip(43,308,city,weather,0x124e);
  now_bar(51,390,on,when,0x116d);
 }else if(face_id==2){
  backdrop(lake_runs);art_status(status,0x1189);
  int h=((t->hour%12)*60+t->minute)%720,m=t->minute*12%720;
  if(!clock_time_valid(t))h=m=0;
  label("12",165,217,68,OCEAN,0);label("6",165,217,263,OCEAN,0);
  label("3",269,311,165,OCEAN,0);label("9",71,111,165,OCEAN,0);
  line(191,179,191+dial[h][0]*69/1000,179+dial[h][1]*69/1000,7,OCEAN);
  line(191,179,191+dial[m][0]*103/1000,179+dial[m][1]*103/1000,4,0xdb07);
  ball(191,179,11,OCEAN);ball(191,179,5,GOLD);
  label(date,365,717,84,0x09a9,1);label(lunar,389,698,123,0x09a9,0);
  now_bar(500,226,on,when,0x1189);
  smaller_time(stamp,422,328,col);
  weather_chip(35,361,city,weather,0x1149);
 }else{
  rect(0,0,800,480,0x0883);store_pixel(surface,0x5ce1,0);
  art_status(status,0);
  label(date,46,46,38,PAPER,1);
  label(lunar,288,555,42,0xee33,0);
  for(int i=0;i<4;i++){
   int x=44+i*170+(i>=2?42:0),k=stamp[i+(i>=2)]-'0';
   if(k<0||k>9)k=11;
   box(x,110,160,216,16,0x4228);box(x,114,160,214,16,0x2106);
   box(x,217,160,110,15,0x18c5);rect(x,217,160,23,0x18c5);
   draw_glyph(surface,x+26,135,clock_large+k,col);
   rect(x,217,160,4,0x0862);
   for(int z=0;z<2;z++)box(x+3+148*z,209,6,20,2,0x528a);
  }
  ball(400,187,10,PEACH);ball(400,251,10,PEACH);
  weather_chip(43,353,city,weather,0x20e6);now_bar(490,361,on,when,0x20e6);
 }
 box(366,449,28,8,4,PAPER);ball(418,453,5,0x73ef);
}

#ifndef PREVIEW
#include "previews.h"
static void style_page(void){
 static const char *names4[]={"极简大字","星球伙伴","山湖晨光","复古翻页"};
 label("返回",24,147,32,MUTED,1);label("时钟风格",0,800,26,PAPER,2);
 for(int i=0;i<4;i++){
  int x=34+i*186,sel=i==face_id;
  box(x,96,174,160,15,sel?GREEN:EDGE);
  box(x+3,99,168,154,13,sel?0x19a4:PANEL);
  for(int y=0;y<96;y++)for(int u=0;u<160;u++)store_pixel(pixel_at(surface,x+7+u,105+y),thumbs[i][y*160+u],255);
  label(names4[i],x,x+174,212,sel?GREEN:LIGHT,1);
 }
 label("时钟颜色",0,800,292,MUTED,1);
 for(int i=0;i<7;i++){
  int x=184+i*72;
  if(selected_color==i){ball(x,371,31,0xffff);ball(x,371,28,HOME_BG);}
  ball(x,371,23,home_colors[i]);
 }
 label("点选后自动保存",0,800,425,0x8450,0);
}
static void forecast_page(const struct clock_time *t,int city){
 const char *days[]={"今天","明天","后天"};
 label("返回",20,147,35,MUTED,1);label("天气预报",0,800,26,PAPER,2);
 box(606,24,159,56,23,PANEL);label("切换城市",606,765,35,GREEN,1);
 city_label(surface,weather_cities[city<0?0:city].name,0,800,84,SKY);
 struct outlook v;
 int f=open(THREE_DAYS,0),n=0;
 if(f>=0){n=read(f,&v,sizeof(v));close(f);}
 if(n!=sizeof(v)||v.city!=(city<0?0:city)||v.date!=t->year*10000+t->month*100+t->day){
  label("暂无预报",0,800,228,MUTED,2);return;
 }
 for(int i=0;i<3;i++){
  int x=37+247*i;
  box(x,138,232,295,28,i?0x1149:0x11ce);
  label(days[i],x,x+232,159,i?PAPER:SKY,1);
  const char *s=conditions(v.code[i]);
  weather_mark(x+116,229,s);label(s,x,x+232,263,PAPER,1);
  char temp[32],rain[32];
  snprintf(temp,32,"%d / %d°C",v.low[i],v.high[i]);label(temp,x,x+232,305,0xff13,2);
  if(v.rain[i]<0)strcpy(rain,"降水暂无");
  else snprintf(rain,32,"降水 %d%%",v.rain[i]);
  label(rain,x,x+232,373,SKY,0);
 }
}
#endif
