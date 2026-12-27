#include "city_glyphs.h"
static int region=-1, region_page;
enum {REG_BACK=120,REG_PREV,REG_NEXT,REG_CELL};
static int city_label(uint8_t *px,const char *s,int x,int right,int y,unsigned color){
 int n=0;
 while(s[n])n++;
 if(right>x)x=(right+x-22*(n/3))/2;
 for(int i=0;i+2<n;i+=3){
  int cp=((s[i]&15)<<12)|((s[i+1]&63)<<6)|(s[i+2]&63);
  unsigned k=0;
  while(k<sizeof(city_codes)/sizeof(city_codes[0])&&city_codes[k]!=cp)++k;
  if(k<sizeof(city_codes)/sizeof(city_codes[0]))draw_glyph(px,x,y,city_font+k,color);
  x+=22;
 }
 return x;
}
static void home_city(uint8_t *px,const char *name,const char *full){
 if(!name){draw_text(px,clock_status,full,44,44,74,HOME_SECONDARY);return;}
 int x=city_label(px,name,44,44,74,HOME_SECONDARY);
 while(*name++){++full;}
 draw_text(px,clock_status,full,x,x,74,HOME_SECONDARY);
}
static int region_item(int k){
 if(region<0)return k<PROVINCES?k:-1;
 for(int i=0;i<WEATHER_CITY_COUNT;i++)if(weather_cities[i].region==region&&k--==0)return i;
 return -1;
}
static int region_pages(void){
 int n=0;
 if(region<0)n=PROVINCES;
 else for(int i=0;i<WEATHER_CITY_COUNT;i++)n+=weather_cities[i].region==region;
 return (n+11)/12;
}
static int region_hit(int x,int y){
 if(y>=20&&y<106&&x>=30&&x<310)return REG_BACK;
 if(y>=110&&y<165){
  if(x>=45&&x<200)return REG_BACK;
  if(x>=480&&x<620&&region_page>0)return REG_PREV;
  if(x>=620&&x<770&&region_page+1<region_pages())return REG_NEXT;
 }
 if(x<48||x>=752||y<171||y>=423)return 0;
 int k=(x-48)/176+4*((y-171)/84);
 if((x-48)%176>=164||(y-171)%84>=72)return 0;
 return region_item(region_page*12+k)<0?0:REG_CELL+k;
}
static void draw_city_picker(uint8_t *px,int selected,const char *weather){
 (void)weather;
 fill_region(px,30,108,770,430,HOME_BG);
 int np=region_pages();
 city_label(px,"返回",48,160,125,HOME_SECONDARY);
 city_label(px,region<0?"选择省份":provinces[region],175,370,125,WEATHER_COLOR);
 char page[]={'1'+region_page,'/','0'+np,0};
 draw_text(px,clock_status,page,374,460,125,HOME_SECONDARY);
 city_label(px,"上一页",480,620,125,region_page?WEATHER_COLOR:HOME_STATUS_MUTED);
 city_label(px,"下一页",620,752,125,region_page+1<np?WEATHER_COLOR:HOME_STATUS_MUTED);
 for(int i=0;i<12;i++){
  int id=region_item(region_page*12+i);
  if(id<0)break;
  int left=48+i%4*176,top=171+i/4*84;
  int active=selected>=0&&id==(region<0?weather_cities[selected].region:selected);
  fill_region(px,left,top,left+164,top+72,active?HOME_STATUS_WIFI:HOME_CITY_BUTTON);
  city_label(px,region<0?provinces[id]:weather_cities[id].name,left,left+164,top+24,active?HOME_BG:WEATHER_COLOR);
 }
}
