enum {T_HOME=60,T_APPS,T_FM,T_ALARM,T_PREV,T_NEXT,T_PLAY,T_LIST,T_TIMER,T_ENABLE,T_EDIT,T_SAVE,T_HUP,T_HDN,T_MUP,T_MDN,T_SNOOZE,T_DISMISS,T_PHONE,T_PAGE,T_STATION};
enum {T_STYLE=150,T_WEATHER,T_CITY,T_CLOSE,T_FACE,T_COLOR=T_FACE+4};
static int hit(int x,int y){
 if(GET(ringing))return y>=300&&y<430?(x<400?T_SNOOZE:T_DISMISS):0;
 if(screen_page==CLOCK){
  if(picker==HOME_PICKER_CITIES)return region_hit(x,y);
  if(picker==HOME_PICKER_COLORS){
   if(y<88&&x<180)return T_CLOSE;
   if(y>=90&&y<=266&&x>=34&&x<772)return T_FACE+(x-34)/186;
   if(y>=330&&y<=413&&x>=148&&x<652)return T_COLOR+(x-148)/72;
   return 0;
  }
  if(picker==3)return y<95?(x>569?T_CITY:x<190?T_CLOSE:0):0;
  if(picker)return 0;
  if(y>=426&&x>=398&&x<505&&!picker)return T_APPS;
  if(face_id){
   int y0=face_id==1?308:face_id==2?361:353;
   if(x>22&&x<416&&y>=y0-6&&y<y0+72)return T_WEATHER;
   int active=face_id==1?(x<341&&y>=382&&y<445):face_id==2?(x>481&&y>=211&&y<289):(x>460&&y>=337&&y<425);
   if(active){if(GET(wanted)>=0)return T_FM;if(GET(enabled_min)>=0)return T_ALARM;}
   if(y>=21&&y<430)return T_STYLE;
   return 0;
  }
  if(x<310&&y<106)return T_WEATHER;
  if(x>120&&x<680&&y>=106&&y<=344)return T_STYLE;
  if(!picker&&y>=352&&y<426&&x>=245&&x<=555){
    if(GET(wanted)>=0)return T_FM;
    if(GET(enabled_min)>=0)return T_ALARM;
  }
  return 0;
 }
 if(y<94&&x<280)return screen_page==APPS?T_HOME:screen_page==LIST?T_FM:screen_page==EDIT?T_ALARM:T_APPS;
 if(screen_page==APPS){
  if(y<92&&x>285&&x<530)return T_PHONE;
  if(y>=419&&x>297&&x<405)return T_HOME;
  if(y<101||y>413||x<36||x>764||(y>248&&y<263))return 0;
  return y<257?(x<400?T_FM:T_ALARM):(x<400?HOME_FILES:HOME_SETTINGS);
 }
 if(screen_page==FM){
  if(y<94&&x>593)return T_LIST;
  if(y<94&&x>320)return T_TIMER;
  if(y>287&&y<418&&x>184&&x<617)return x<328?T_PREV:x>472?T_NEXT:T_PLAY;
 }
 if(screen_page==LIST){
  if(y<90&&x>=285&&x<585&&total>4)return T_PAGE;
  if(x>=32&&x<768&&y>=94&&y<454){
   int i=list_page*4+(y-94)/90;
   return i<total?T_STATION+slots[i]:0;
  }
 }
 if(screen_page==ALARM){
  if(y>105&&y<256)return x>570?T_ENABLE:T_EDIT;
  if(x>259&&x<541&&y>=320&&y<421)return T_EDIT;
 }
 if(screen_page==EDIT){
  if(y<90&&x>616)return T_SAVE;
  if(x>=218&&x<=582&&y>=90&&y<374&&(y<174||y>287))return (x<400?T_HUP:T_MUP)+(y>287);
 }
 return 0;
}
static void action(int k){
 if(k>=T_FACE&&k<T_COLOR+7){
  int color=k>=T_COLOR,id=k-(color?T_COLOR:T_FACE);
  if(color){if(save_choice(color_path,color_temp_path,id))stored_color=selected_color=id;}
  else if(save_choice(STYLEPATH,STYLEPATH ".tmp",id))face_id=id;
  picker=0;return;
 }
 if(k==T_STYLE){picker=HOME_PICKER_COLORS;return;}
 if(k==T_WEATHER){picker=3;return;}
 if(k==T_CITY){picker=HOME_PICKER_CITIES;region=-1;region_page=0;return;}
 if(k==T_CLOSE){picker=0;return;}
 if(k>=REG_BACK&&k<REG_CELL+12&&picker==HOME_PICKER_CITIES){
  if(k==REG_BACK){
   if(region<0)picker=0;
   else {region_page=region/12;region=-1;}
  }else if(k==REG_PREV){if(region_page>0)region_page--;}
  else if(k==REG_NEXT){if(region_page+1<region_pages())region_page++;}
  else {
   int id=region_item(region_page*12+k-REG_CELL);
   if(id<0)return;
   if(region<0){region=id;region_page=0;}
   else if(id==selected_city||save_choice(WEATHER_CITY_PREF,WEATHER_CITY_PREF ".tmp",id)){
    selected_city=id;picker=0;
   }
  }
  return;
 }
 switch(k){
 case T_HOME:screen_page=CLOCK;picker=0;break;
 case T_APPS:screen_page=APPS;picker=0;break;
 case T_FM:screen_page=FM;break;
 case T_PHONE:screen_page=PHONE;phone_poll();break;
 case T_LIST:screen_page=LIST;list_page=slot_index(station)/4;break;
 case T_PAGE:list_page=(list_page+1)%((total+3)/4);break;
 case T_NEXT:case T_PREV:tune(slots[(slot_index(station)+total+(k==T_PREV?-1:1))%total]);break;
 case T_PLAY:
  if(GET(wanted)<0)tune(station);
  else if(GET(phase)==FAILED){stop_radio();tune(station);}
  else stop_radio();
  break;
 case T_TIMER:{
  int secs[]={0,900,1800,3600};sleep_choice=(sleep_choice+1)%4;
  SET(stop_at,sleep_choice?time(0)+secs[sleep_choice]:0);break;}
 case T_ALARM:screen_page=ALARM;break;
 case T_EDIT:screen_page=EDIT;edit_min=alarm_min;break;
 case T_ENABLE:save_alarm(alarm_min,GET(enabled_min)<0);break;
 case T_SAVE:save_alarm(edit_min,1);screen_page=ALARM;break;
 case T_HUP:case T_HDN:edit_min=(edit_min+(k==T_HUP?60:1380))%1440;break;
 case T_MUP:case T_MDN:edit_min=edit_min/60*60+(edit_min%60+(k==T_MUP?1:59))%60;break;
 case T_SNOOZE:case T_DISMISS:SET(dismiss,k==T_SNOOZE?2:1);screen_page=CLOCK;picker=0;break;
 default:if(k>=T_STATION&&k<T_STATION+COUNT){tune(k-T_STATION);screen_page=FM;}
 }
}
static int press_x,press_y,far_x,far_y,dragging;
static int mag(int x){return x<0?-x:x;}
static int gesture(const struct native_touch *e){
 if(e->action==0){press_x=e->x;press_y=e->y;far_x=far_y=0;dragging=1;return 0;}
 if(!dragging)return 1;
 if(e->x||e->y){
  int dx=e->x-press_x,dy=e->y-press_y;
  if(mag(dx)>mag(far_x))far_x=dx;
  if(mag(dy)>mag(far_y))far_y=dy;
 }
 if(e->action!=1)return 0;
 dragging=0;
 if(mag(far_x)<26&&mag(far_y)<26)return 0;
 pressed_button=0;
 if(picker==HOME_PICKER_CITIES&&!GET(ringing)&&mag(far_x)>66&&mag(far_x)>mag(far_y)){
  action(far_x<0?REG_NEXT:REG_PREV);repaint_home();return 1;
 }
 if(!picker&&!GET(ringing)&&mag(far_x)>66&&mag(far_x)*2>mag(far_y)*3){
  if(screen_page==LIST&&total>4){int count=(total+3)/4;list_page=(list_page+count+(far_x<0?1:-1))%count;}
  else if(screen_page==CLOCK&&far_x<0)action(T_APPS);
  else if(far_x>0&&screen_page!=CLOCK)action(screen_page==LIST?T_FM:screen_page==EDIT?T_ALARM:screen_page==APPS?T_HOME:T_APPS);
  repaint_home();
 }
 return 1;
}
