/* Included by launcher_clock.c. Only the playback worker calls the native player. */
extern int usleep(unsigned);
extern int time(int *);
extern int pthread_create(unsigned long *,const void *,void *(*)(void *),void *);
extern int pthread_detach(unsigned long);
extern char *strstr(const char*,const char*);
extern int snprintf(char*, unsigned, const char*, ...);
#include "station.h"
enum {CLOCK=0,APPS,FM,LIST,ALARM,EDIT,PHONE};
enum {STOPPED,CONNECTING,PLAYING,BUFFERING,FAILED,PAUSED,RETRY};
#define GET(x) __atomic_load_n(&(x),__ATOMIC_ACQUIRE)
#define SET(x,y) __atomic_store_n(&(x),(y),__ATOMIC_RELEASE)
static int tune_seq;
static int screen_page, station, edit_min=450;
static int wanted=-1, phase, enabled_min=-1, alarm_min=450, ringing, snooze, stop_at;
static int dismiss, started, sleep_choice, last_display=-1;
static int day_min(int now){return (now/60)%1440;}
static int slots[COUNT]={0,1,2,3},total=4,list_page=0,revision=-1;
static char phone_addr[32],phone_pin[10];
static int slot_index(int id){
 for(int n=0;n<total;n++)if(slots[n]==id)return n;
 return -1;
}
static int get_station(int id,struct station_file *s){
 if(id<4||id>=COUNT)return 0;
 char file[80];snprintf(file,sizeof(file),STATIONFILE,id);
 int fd=open(file,0);if(fd<0)return 0;
 int n=read(fd,s,sizeof(*s));close(fd);
 return n==sizeof(*s)&&!s->url[383]&&s->url[0]=='h'&&s->url[1]=='t'&&s->url[2]=='t'&&s->url[3]=='p';
}
static int read_alarm(void){
 char s[6];int f=open(ALARMPATH,0);if(f<0)return 0;
 int n=read(f,s,6);close(f);if(n!=5||s[4]!='\n')return 0;
 int v=0;for(int i=0;i<4;i++){if(s[i]<'0'||s[i]>'9')return 0;v=v*10+s[i]-'0';}
 if(v>2879)return 0;
 int a=v%1440,enabled=v>=1440?a:-1;
 if(a==alarm_min&&enabled==GET(enabled_min))return 0;
 alarm_min=a;SET(enabled_min,enabled);SET(snooze,0);
 if(enabled<0&&GET(ringing))SET(dismiss,1);
 return 1;
}
static void save_alarm(int min,int on){
 char s[8];snprintf(s,sizeof(s),"%04d\n",min+(on?1440:0));
 int fd=open(ALARMPATH ".touch",01101,0600);if(fd<0)return;
 int ok=write(fd,s,5)==5;
 extern int fsync(int);
 if(ok)ok=fsync(fd)==0;
 if(close(fd))ok=0;
 if(ok&&rename(ALARMPATH ".touch",ALARMPATH)==0){read_alarm();SET(snooze,0);}
 else unlink(ALARMPATH ".touch");
}
static const char *source[5][2]={
 {"http://ngcdn001.cnr.cn/live/zgzs/index.m3u8","http://ngcdn002.cnr.cn/live/zgzs/index.m3u8"},
 {"http://lhttp-hw.qtfm.cn/live/270/64k.mp3","http://lhttp.qingting.fm/live/270/64k.mp3"},
 {"https://brtv-radiolive.rbc.cn/alive/fm945.m3u8","http://lhttp.qingting.fm/live/339/64k.mp3"},
 {"https://brtv-radiolive.rbc.cn/alive/fm1039.m3u8","http://lhttp.qingting.fm/live/336/64k.mp3"},
 {"file:///usr/local/resource/swf/alarm/alarm_tts.mp3","file:///usr/local/resource/swf/alarm/alarm_tts.mp3"}
};
static void trace(int target,int state,int error){
 char b[96];int n=snprintf(b,sizeof(b),"time=%d station=%d phase=%d error=%d\n",time(0),target,state,error);
 int f=open("/tmp/desk-fm-state.new",01101,0600);
 if(f>=0){int ok=write(f,b,n)==n;close(f);if(ok)rename("/tmp/desk-fm-state.new","/tmp/desk-fm-state");}
}
static void *radio_loop(void *unused){
 (void)unused;
 void *l=dlopen("libmusic_player_api.so",2);
 void *(*op)(void)=l?dlsym(l,"mp_open"):0;
 int (*set)(void*,const char*)=l?dlsym(l,"mp_set_file"):0;
 int (*play)(void*)=l?dlsym(l,"mp_play"):0;
 int (*stop)(void*)=l?dlsym(l,"mp_stop"):0;
 int (*release)(void*)=l?dlsym(l,"mp_close"):0;
 int (*status)(void*,int*)=l?dlsym(l,"mp_get_status"):0;
 int (*error)(void*,int*)=l?dlsym(l,"mp_get_errno"):0;
 if(!op||!set||!play||!stop||!release||!status||!error){trace(-1,FAILED,-1);SET(phase,FAILED);return 0;}
 void *m=0; int active=-1, retried=0, start=0, retry=0, last_alarm=-1, end=0, prev=-1, seq=0, idle_after=0, since=0;
 for(;;){
  int t=time(0), min=GET(enabled_min), due=GET(snooze);
  if((min>=0 && min==day_min(t) && last_alarm!=t/60)||(due>0 && t>=due)){
    last_alarm=t/60;SET(snooze,0);SET(ringing,1);end=t+55;
  }
  int off=__atomic_exchange_n(&dismiss,0,__ATOMIC_ACQ_REL);
  if(GET(ringing)&&(off||t>=end)){SET(ringing,0);if(off==2)SET(snooze,t+300);}
  if(GET(stop_at)>0&&t>=GET(stop_at)){SET(wanted,-1);SET(stop_at,0);}
  int target=GET(ringing)?BELL:GET(wanted),silent=0;
  if(target>=0){
    char buf[96];int f=open("/tmp/sair_state.json",0);
    if(f>=0){int n=read(f,buf,95);close(f);if(n>0){buf[n]=0;if(!strstr(buf,"Idle"))idle_after=t+2;}}
    if(t<idle_after){target=-1;silent=1;}
  }
  if(active!=target || seq!=GET(tune_seq)){
    seq=GET(tune_seq);
    if(m){stop(m);release(m);m=0;}
    active=target;retried=0;retry=0;since=t;
  }
  int state=silent?PAUSED:STOPPED,err=0;
  if(target>=0 && target<=BELL){
    state=RETRY;
    if(retried>2 && target!=BELL)state=FAILED;
    else if(t>=retry){
      int bad=0,st=0;
      if(!m){
       SET(phase,CONNECTING);start=since=t;m=op();
       struct station_file custom;
       const char *url=target==BELL?source[4][0]:target<4?source[target][retried%2]:get_station(target,&custom)?custom.url:0;
       if(!m||!url||set(m,url)<0||play(m)<0)bad=1;
      }
      if(!bad){
       if(status(m,&st)<0||error(m,&err)<0||err)bad=1;
       if(st==2){state=PLAYING;since=t;if(t-start>35)retried=0;}
       else if(st==4)state=BUFFERING;
       else state=CONNECTING;
       if(t-since>22 || (st!=2&&st!=4&&t-start>3 && target==BELL))bad=1;
      }
      if(bad){
       if(m){stop(m);release(m);m=0;}
       if(target!=BELL)retried++;
       retry=t+1;state=RETRY;
      }
    }
  }
  SET(phase,state);
  int stamp=state+16*(target+1);
  if(stamp!=prev){trace(target,state,err);prev=stamp;}
  usleep(target>=0||silent?220000:450000);
 }
 return 0;
}
static int face_id;
static void init_radio(void){
 int saved=load_choice(STYLEPATH,4);face_id=saved<0?1:saved;
 if(started)return;
 started=1;read_alarm();
 unsigned long id;
 if(!pthread_create(&id,0,radio_loop,0))pthread_detach(id);
 else {trace(-1,FAILED,-2);SET(phase,FAILED);}
}
static void tune(int id){station=id;SET(phase,CONNECTING);SET(wanted,station);__atomic_add_fetch(&tune_seq,1,__ATOMIC_RELEASE);}
static void stop_radio(void){SET(wanted,-1);SET(stop_at,0);sleep_choice=0;SET(phase,STOPPED);}
static int changed_panel(void){
 int v=GET(phase)+16*GET(ringing)+32*(GET(wanted)+1)+1024*(GET(stop_at)!=0)+2048*(GET(snooze)!=0);
 if(v==last_display)return 0;
 last_display=v;return 1;
}



static int phone_poll(void){
 int dirty=read_alarm();
 int saved=load_choice(STYLEPATH,4);
 if(saved>=0&&saved!=face_id){face_id=saved;dirty=1;}
 if(screen_page==CLOCK&&picker==3)dirty=1;
 int city=load_choice(WEATHER_CITY_PREF,WEATHER_CITY_COUNT),color=load_choice(color_path,HOME_COLOR_COUNT);
 if(city>=0&&city!=selected_city){selected_city=city;dirty=1;}
 if(color>=0&&color!=stored_color){selected_color=stored_color=color;dirty=1;}
 if(screen_page==PHONE){
  char a[32]={0};int f=open(ADDRESS,0);
  if(f>=0){read(f,a,30);close(f);}
  if(strcmp(a,phone_addr)){strcpy(phone_addr,a);dirty=1;}
  if(!phone_pin[0]){f=open(PINFILE,0);if(f>=0){read(f,phone_pin,8);close(f);dirty=1;}}
 }
 int f=open(INDEX,0);
 if(f>=0){
  unsigned info[2];int n=read(f,info,8);close(f);
  if(n==8&&(int)info[1]!=revision){
   revision=info[1];total=4;
   for(int k=4;k<COUNT;k++)if(info[0]&(1u<<k))slots[total++]=k;
   if(slot_index(station)<0){station=0;stop_radio();}
   else if(station>=4&&GET(wanted)>=0)tune(station);
   if(list_page*4>=total)list_page=(total-1)/4;
   dirty=1;
  }
 }
 if(!rename(COMMAND,COMMAND ".reading")){
  int id=-99;f=open(COMMAND ".reading",0);
  if(f>=0){int n=read(f,&id,4);close(f);if(n!=4)id=-99;}
  unlink(COMMAND ".reading");
  if(id==-2&&GET(ringing))SET(dismiss,1);
  else if(id==-1)stop_radio();
  else if(slot_index(id)>=0){tune(id);list_page=slot_index(id)/4;}
  dirty=1;
 }
 return dirty;
}
