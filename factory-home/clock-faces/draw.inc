/* 800x480 RGB565 + opacity. All painting runs on the native launcher's GUI thread. */
#define GREEN 0x7fac
#define LIGHT 0xe7bd
#define PANEL 0x1124
#define EDGE 0x2a47
#define MUTED 0xb638
#define GOLD 0xfeac
static const char *names[]={"中国之声","上海新闻广播","北京新闻广播","北京交通广播"};
static const char *bands[]={"CNR 1","FM 93.4","FM 94.5","FM 103.9"};
static const char *phases[]={"已停止","连接中","正在播放","缓冲中","连接失败，点播放重试","语音对话中","正在重连"};
static const char *timers[]={"定时关闭","15分钟","30分钟","60分钟"};
static uint8_t *surface;
static void rect(int x,int y,int w,int h,unsigned color){
 fill_region(surface,x,y,x+w,y+h,color);
}
static void box(int x,int y,int w,int h,int r,unsigned color){
 int dx=r;
 for(int j=0;j<r;j++){
  while(dx>0&&(r-dx+1)*(r-dx+1)+(r-j)*(r-j)<=r*r)--dx;
  rect(x+dx,y+j,w-2*dx,1,color);rect(x+dx,y+h-1-j,w-2*dx,1,color);
 }
 if(h>2*r)rect(x,y+r,w,h-2*r,color);
}
static void ball(int x,int y,int r,unsigned col){box(x-r,y-r,2*r,2*r,r,col);}
static void line(int x,int y,int X,int Y,int r,unsigned col){
 int dx=X-x,dy=Y-y;int n=dx<0?-dx:dx,m=dy<0?-dy:dy;if(m>n)n=m;
 for(int i=0;i<=n&&n;i++)ball(x+dx*i/n,y+dy*i/n,r,col);
}
static void frame(int x,int y,int w,int h,int r,int edge){
 box(x,y,w,h,r,edge);box(x+1,y+1,w-2,h-2,r-1,PANEL);
}
static void label(const char *s,int left,int right,int top,unsigned col,int size){
 draw_text(surface,size==3?clock_title:size==2?clock_weather:size==1?clock_date:clock_status,s,left,right,top,col);
}
static void arrow(int x,int y,int dx,int col){
 line(x+dx,y-12,x,y,2,col);line(x,y,x+dx,y+12,2,col);
}
static void icon(int i,int x,int y,int col){
 box(x-40,y-40,80,80,23,i==0?0x19a4:i==1?0x21a3:i==2?0x1146:0x1925);
 if(i==0){
  line(x-18,y-10,x+15,y-23,2,col);
  box(x-23,y-12,46,34,7,col);box(x-19,y-8,38,26,4,0x19a4);
  rect(x-15,y-3,30,3,col);rect(x+6,y-5,4,7,col);
  ball(x+9,y+10,5,col);rect(x-15,y+7,11,3,col);rect(x-15,y+12,11,3,col);
 }else if(i==1){
  ball(x,y+2,20,col);ball(x,y+2,16,0x21a3);line(x,y-7,x,y+3,2,col);line(x,y+3,x+6,y+7,2,col);
  for(int k=-1;k<=1;k+=2){line(x+k*12,y-21,x+k*21,y-12,2,col);line(x+k*12,y+16,x+k*17,y+22,2,col);}
 }else if(i==2){
  box(x-23,y-12,46,30,5,col);box(x-23,y-18,20,12,4,col);
  rect(x-19,y-8,38,22,0x1146);rect(x-19,y-14,12,8,0x1146);rect(x-21,y-3,42,4,col);
 }else for(int k=-1;k<=1;k++){
  box(x-21,y+13*k-2,42,4,2,col);box(x+(k==0?8:-10)-2,y+13*k-7,5,14,2,col);
 }
}
static void station_title(int id,int left,int right,int y,int color,int size){
 if(id<4){label(names[id],left,right,y,color,size);return;}
 struct station_file f;
 if(!get_station(id,&f)){label("自定义电台",left,right,y,color,1);return;}
 int w=size==3?500:size==1?288:200;
 if(right>left&&w>right-left)w=right-left;
 int h=size==3?55:size==1?32:24;
 int x0=left==right?left:(left+right-w)/2;
 for(int row=0;row<h;row++)for(int x=0;x<w;x++){
  int p=row*H/h*W+x*W/w;
  int a=(f.mask[p/2]>>(p%2?0:4))&15;
  if(a){
   uint8_t *b=pixel_at(surface,x0+x,y+row);unsigned bg=b[0]+b[1]*256;
   int rr=((color>>11)*a+(bg>>11)*(15-a))/15;
   int gg=(((color>>5)&63)*a+((bg>>5)&63)*(15-a))/15;
   int bb=((color&31)*a+(bg&31)*(15-a))/15;
   store_pixel(b,rr*2048+gg*32+bb,255);
  }
 }
}
static void digits5(char *out,int value){
 int h=value/60,m=value%60;
 out[0]='0'+h/10;out[1]='0'+h%10;out[2]=':';out[3]='0'+m/10;out[4]='0'+m%10;out[5]=0;
}
static void dots(void){
 int x=screen_page==CLOCK?380:420;
 box(x-14,447,28,10,5,GREEN);ball(800-x,452,5,0x4b29);
}
#include "faces.inc"
static void panel_paint(uint8_t *pixels,const struct clock_time *t,const char *weather,const struct home_status *status,int color_index,enum home_picker pick,int city){
 surface=pixels;
 rect(0,0,800,480,HOME_BG);
 store_pixel(pixels,0x5ce1,0);
 int on=GET(wanted)>=0, ringing_now=GET(ringing), state=GET(phase);
 if(!GET(stop_at))sleep_choice=0;
 char stamp[8],when[8];digits5(stamp,t->hour*60+t->minute);digits5(when,alarm_min);
 if(ringing_now){
  icon(1,400,79,GOLD);label("闹钟",0,800,137,GOLD,2);
  label(stamp,0,800,201,LIGHT,3);
  frame(76,317,308,90,32,EDGE);label("稍后 5 分钟",76,384,344,LIGHT,1);
  box(416,317,308,90,32,GREEN);label("关闭铃声",416,724,344,HOME_BG,1);return;
 }
 if(screen_page==CLOCK){
  if(pick==HOME_PICKER_COLORS){style_page();return;}
  if(pick==3){forecast_page(t,city);return;}
  if(!pick&&face_id){art_clock(t,weather,status,color_index,city,stamp,on,when);return;}
  clock_draw_home(pixels,t,weather,status,color_index,pick,city);
  if(!pick){
   if(on||GET(enabled_min)>=0){
    frame(262,363,276,62,30,EDGE);
    if(on){
     for(int i=0;i<5;i++){int h=i==2?14:i%2?10:6;rect(287+6*i,394-h,3,h*2,GREEN);}
     if(state==FAILED)label("连接失败",311,526,377,LIGHT,1);else station_title(station,311,526,377,LIGHT,1);
    }else{
     label(GET(snooze)?"稍后提醒":"闹钟",272,405,380,GOLD,0);
     label(when,410,514,377,LIGHT,1);
    }
   }
   dots();
  }
  return;
 }
 arrow(48,51,12,MUTED);
 if(screen_page!=FM&&screen_page!=EDIT)draw_home_status(pixels,status);
 const char *head=screen_page==PHONE?"手机管理":screen_page==APPS?stamp:screen_page==FM?"网络电台":screen_page==LIST?"选择电台":screen_page==ALARM?"闹钟":"调整时间";
 label(head,82,82,34,LIGHT,1);
 if(screen_page==PHONE){
  label("手机连接同一无线网络，用浏览器打开",0,800,120,MUTED,1);
  if(phone_addr[0]){
   char address[50];snprintf(address,sizeof(address),"http://%s",phone_addr);
   label(address,0,800,176,LIGHT,2);
   frame(157,261,486,142,26,EDGE);
   label("配对码",0,800,278,MUTED,0);
   label(phone_pin,0,800,311,GREEN,3);
  }else label("等待网络连接",0,800,229,LIGHT,2);
 }else if(screen_page==APPS){
  frame(312,22,176,54,24,EDGE);label("手机管理",312,488,35,LIGHT,0);
  const char *text[]={"网络电台","闹钟","文件管理","设置"};
  const unsigned col[]={GREEN,GOLD,0x7e9f,0xc5bf};
  for(int i=0;i<4;i++){
   int x=44+i%2*365,y=104+i/2*162;
   frame(x,y,347,144,26,EDGE);icon(i,x+70,y+72,col[i]);
   int sub=(i==0&&on)||(i==1&&GET(enabled_min)>=0);
   label(text[i],x+131,x+131,y+(sub?32:49),LIGHT,2);
   if(sub){if(!i)station_title(station,x+131,x+131,y+83,MUTED,0);else label(when,x+131,x+131,y+83,MUTED,0);}
  }dots();
 }else if(screen_page==FM){
  label(timers[sleep_choice],348,550,38,MUTED,0);
  for(int i=0;i<3;i++){rect(659,40+i*9,4,3,LIGHT);rect(668,40+i*9,20,3,LIGHT);}
  label("选台",695,766,34,LIGHT,1);
  station_title(station,0,800,99,LIGHT,3);label(station<4?bands[station]:"自定义电台",0,800,166,MUTED,1);
  for(int i=-30;i<=30;i++){int x=400+i*11,h=!i?29:i%5?8:15;int k=i<0?-i:i;
   int g=32-k;box(x-1,248-h,i?3:5,h*2,1,i?((g/3)<<11|g<<5|g/3):GREEN);}
  for(int i=-1;i<=1;i+=2){
   int x=400+i*145;ball(x,352,40,EDGE);ball(x,352,39,PANEL);
   rect(x+i*12-2,338,4,28,LIGHT);
   for(int j=0;j<21;j++){int h=14-j*3/5;rect(x+i*(j-12),352-h,1,h*2,LIGHT);}
  }
  ball(400,352,51,GREEN);
  if(on&&state!=FAILED)box(384,336,32,32,4,HOME_BG);
  else for(int j=0;j<34;j++){int h=21-j*3/5;rect(388+j,352-h,1,h*2,HOME_BG);}
  label(phases[on?state:STOPPED],0,800,418,state==FAILED?GOLD:on?GREEN:MUTED,0);
 }else if(screen_page==LIST){
  if(total>4){
   char page[32];snprintf(page,sizeof(page),"%d/%d  下一页",list_page+1,(total+3)/4);
   frame(306,21,196,56,23,EDGE);label(page,306,502,35,LIGHT,0);
  }
  for(int j=0;j<4&&list_page*4+j<total;j++){
   int idx=list_page*4+j,i=slots[idx];
   int y=94+90*j;frame(44,y,712,78,18,i==station?GREEN:EDGE);
   char num[]={'0'+(idx+1)/10,'0'+(idx+1)%10,0};label(num,60,133,y+24,MUTED,0);station_title(i,149,149,y+21,i==station?GREEN:LIGHT,1);
   label(i<4?bands[i]:"自定义",530,681,y+25,MUTED,0);
   if(i==station){line(696,y+39,704,y+47,2,GREEN);line(704,y+47,720,y+30,2,GREEN);}
  }
 }else if(screen_page==ALARM){
  int active=GET(enabled_min)>=0;
  frame(44,111,712,138,24,EDGE);label(when,78,78,124,LIGHT,3);
  label(GET(snooze)?"稍后提醒":"每天",82,82,200,MUTED,0);
  box(630,156,86,48,24,active?GREEN:0x4349);ball(active?692:654,180,19,active?HOME_BG:LIGHT);
  frame(283,334,234,72,33,EDGE);label("调整时间",283,517,352,LIGHT,1);
 }else if(screen_page==EDIT){
  label("保存",650,769,34,GREEN,1);digits5(when,edit_min);
  label(":",350,450,200,LIGHT,3);when[2]=0;
  for(int i=0;i<2;i++){
   int x=300+200*i;
   label(when+i*3,x-75,x+75,200,LIGHT,3);
   for(int k=-1;k<=1;k+=2){int y=231+k*104;frame(x-74,y-36,148,72,20,EDGE);
    rect(x-14,y-2,28,4,GREEN);if(k==-1)rect(x-2,y-14,4,28,GREEN);}
  }
  label("每天",0,800,408,MUTED,0);
 }
}
