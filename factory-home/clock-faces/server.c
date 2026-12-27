#include "national.h"
/* Local network control for a single Zhiban. No shell commands or arbitrary file paths. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include "station.h"
#define PORT 9002
#define CITY "/var/upgrade/desk-clock-city"
#define COLOR "/var/upgrade/desk-clock-color"
static char pin[10],ip[16],req[16384],out[30000],page[58000];
static int page_size,serial=0;
static unsigned masks;
static char *titles[]={"中国之声","上海新闻广播","北京新闻广播","北京交通广播"};
static int load(const char *path,void *dst,int size) {
 int fd=open(path,O_RDONLY);if(fd<0)return -1;
 int n=read(fd,dst,size);close(fd);return n;
}
static int save(const char *path,const void *s,int n) {
 char tmp[160];snprintf(tmp,sizeof(tmp),"%s.web",path);
 int fd=open(tmp,O_WRONLY|O_CREAT|O_TRUNC,0600);if(fd<0)return 0;
 int ok=write(fd,s,n)==n;
 if(ok && !strncmp(path,"/var/",5))ok=!fsync(fd);
 if(close(fd))ok=0;
 if(ok&&!rename(tmp,path))return 1;
 unlink(tmp);return 0;
}
static int number(const char *s,int upper){
 if(!*s)return -1;
 int x=0;
 while(*s){
  if(*s<'0'||*s>'9')return -1;
  x=x*10+*s++-'0';if(x>upper)return -1;
 }
 return x;
}
static int choice(const char *f,int bound,int fallback){
 char b[8];int n=parse_pref(b,load(f,b,sizeof(b)),bound);return n<0?fallback:n;
}
static int station(int i,struct station_file *s){
 char path[100];snprintf(path,sizeof(path),STATIONFILE,i);
 return load(path,s,sizeof(*s))==sizeof(*s)&&s->name[0]&&!s->name[48]&&!s->url[383];
}
static void refresh(void){
 masks=15;struct station_file s;
 for(int i=4;i<COUNT;i++)if(station(i,&s))masks|=1u<<i;
 unsigned info[2]={masks,++serial};save(INDEX,info,sizeof(info));
}
static char *quote(char *p,const char *s){
 *p++='"';
 for(;*s;s++){
  if(*s=='"'||*s=='\\')*p++='\\';
  if((unsigned char)*s>=32)*p++=*s;
 }
 *p++='"';*p=0;return p;
}
static int state(void){
 int val=450,play=-1,phase=0,err=0;
 char r[128]={0},weather[72]={0},a[8]={0};
 if(load(ALARMPATH,a,7)==5){a[4]=0;int v=number(a,2879);if(v>=0)val=v;}
 load("/tmp/desk-fm-state",r,127);
 sscanf(r,"time=%*d station=%d phase=%d error=%d",&play,&phase,&err);
 load("/tmp/desk-home-weather",weather,71);
 char *p=out;
 p+=sprintf(p,"{\"city\":%d,\"color\":%d,\"alarm\":%d,\"enabled\":%s,\"station\":%d,\"phase\":%d,\"clock\":%u,\"weather\":",choice(CITY,WEATHER_CITY_COUNT,0),choice(COLOR,7,0),val%1440,val>=1440?"true":"false",play,phase,(unsigned)time(0)%86400);
 p=quote(p,weather);p+=sprintf(p,",\"face\":%d,\"stations\":[",choice(STYLEPATH,4,1));
 for(int i=0;i<COUNT;i++){
  struct station_file f;
  if(i>=4&&(!(masks&(1u<<i))||!station(i,&f)))continue;
  p+=sprintf(p,"%s{\"id\":%d,\"name\":",i?",":"",i);
  p=quote(p,i<4?titles[i]:f.name);
  if(i>=4){p+=sprintf(p,",\"url\":");p=quote(p,f.url);}
  *p++='}';
 }
 p+=sprintf(p,"]}");return p-out;
}
static int hexval(unsigned char c){
 if(c>='0'&&c<='9')return c-'0';
 if(c>='a'&&c<='f')return c-'a'+10;
 return -1;
}
static int valid_url(const char *url){
 int off=!strncmp(url,"http://",7)?7:!strncmp(url,"https://",8)?8:0;
 if(!off||strlen(url)>380)return 0;
 const char *p=url+off,*start=p;
 while(*p&&*p!='/'&&*p!='?'&&*p!=':'){
  if(!isalnum((unsigned char)*p)&&*p!='.'&&*p!='-')return 0;
  p++;
 }
 if(p-start<3||p-start>190||!memchr(start,'.',p-start))return 0;
 if(*p==':'){p++;int n=0;if(!isdigit(*p))return 0;while(isdigit(*p)){n=n*10+*p++-'0';if(n>65535)return 0;}if(!n)return 0;}
 if(*p&&*p!='/'&&*p!='?')return 0;
 for(;*p;p++)if((unsigned char)*p<33||(unsigned char)*p>126||strchr("\\\"<>",*p))return 0;
 return 1;
}
static int modify(char *cmd){
 char *v=strchr(cmd,'\n');if(!v)return 400;*v++=0;
 if(!strcmp(cmd,"city")||!strcmp(cmd,"color")){
  int city=cmd[1]=='i',n=number(v,city?WEATHER_CITY_COUNT-1:6);if(n<0)return 400;
  char b[8];int size=snprintf(b,sizeof(b),"%d\n",n);return save(city?CITY:COLOR,b,size)?200:507;
 }
 if(!strcmp(cmd,"face")){
  int n=number(v,3);if(n<0)return 400;
  char b[2]={'0'+n,'\n'};return save(STYLEPATH,b,2)?200:507;
 }
 if(!strcmp(cmd,"alarm")){
  int n=number(v,2879);if(n<0)return 400;char a[8];snprintf(a,sizeof(a),"%04d\n",n);
  return save(ALARMPATH,a,5)?200:507;
 }
 if(!strcmp(cmd,"play")||!strcmp(cmd,"stop")||!strcmp(cmd,"dismiss")){
  int i=!strcmp(cmd,"stop")?-1:!strcmp(cmd,"dismiss")?-2:number(v,COUNT-1);
  if(!strcmp(cmd,"play")&&(i<0||!(masks&(1u<<i))))return 400;
  return save(COMMAND,&i,4)?200:503;
 }
 if(!strcmp(cmd,"delete")){
  int i=number(v,COUNT-1);if(i<4)return 400;
  char path[96];snprintf(path,sizeof(path),STATIONFILE,i);
  if(unlink(path))return 409;
  refresh();return 200;
 }
 if(strcmp(cmd,"station"))return 400;
 char *name=strchr(v,'\n');if(!name)return 400;*name++=0;
 char *url=strchr(name,'\n');if(!url)return 400;*url++=0;
 char *pix=strchr(url,'\n');if(!pix)return 400;*pix++=0;
 int id=number(v,COUNT-1);
 if(!id){for(id=4;id<COUNT&&(masks&(1u<<id));id++){ }if(id==COUNT)return 409;}
 if(id<4||!*name||strlen(name)>48||strpbrk(name,"\t\r")||!valid_url(url)||strlen(pix)!=W*H)return 400;
 struct station_file f={0};strcpy(f.name,name);strcpy(f.url,url);
 for(unsigned j=0;j<sizeof(f.mask);j++){
  int a=hexval(pix[2*j]),b=hexval(pix[2*j+1]);if(a<0||b<0)return 400;
  f.mask[j]=(a<<4)|b;
 }
 char path[96];snprintf(path,sizeof(path),STATIONFILE,id);
 if(!save(path,&f,sizeof(f)))return 507;
 refresh();return 200;
}
static void sendall(int fd,const char *p,int n){
 while(n>0){int s=send(fd,p,n,MSG_NOSIGNAL);if(s<=0)return;p+=s;n-=s;}
}
static void reply(int fd,int code,const char *body,int size,int html){
 char h[700];
 int n=snprintf(h,sizeof(h),"HTTP/1.1 %d %s\r\nContent-Type: %s; charset=utf-8\r\nContent-Length: %d\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'; form-action 'self'\r\nConnection: close\r\n\r\n",code,code==200?"OK":"Error",html?"text/html":"application/json",size);
 sendall(fd,h,n);sendall(fd,body,size);
}
#define FAIL(n) do{reply(fd,n,"{}",2,0);return;}while(0)
static void serve(int fd){
 static unsigned failures;static time_t delay;
 struct timeval tv={3,0};
 setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
 int n=0,len=-1,auth=0;char *end=0;
 while(n<14000){
  int z=recv(fd,req+n,14000-n,0);if(z<=0)return;
  n+=z;req[n]=0;
  if(!end){
   end=strstr(req,"\r\n\r\n");if(!end){if(n>4096)FAIL(400);continue;}
   if(end-req>4096)FAIL(400);
   *end=0;end+=4;
   int home=!strncmp(req,"GET / HTTP/1.",13);
   if(!home&&strncmp(req,"POST /api HTTP/1.",17))FAIL(404);
   char *tmp,*p=strtok_r(req,"\r\n",&tmp);int host=0;
   char expected[48];snprintf(expected,sizeof(expected),"%s:%d",ip,PORT);
   while((p=strtok_r(0,"\r\n",&tmp))){
    char *v=strchr(p,':');if(!v)FAIL(400);*v++=0;while(*v==' '||*v=='\t')v++;
    if(!strcasecmp(p,"Host"))host=!strcmp(expected,v);
    else if(!strcasecmp(p,"X-Desk-Key"))auth=!strcmp(v,pin);
    else if(!strcasecmp(p,"Transfer-Encoding"))FAIL(400);
    else if(!strcasecmp(p,"Content-Length")){if(len>=0)FAIL(400);len=number(v,9800);if(len<0)FAIL(413);}
   }
   if(!host)FAIL(403);
   if(home){reply(fd,200,page,page_size,1);return;}
   if(len<=0||len+(end-req)>14000)FAIL(400);
  }
  if(req+n-end<len)continue;
  if(time(0)<delay)FAIL(429);
  if(!auth){if(++failures>=8){failures=0;delay=time(0)+30;}FAIL(401);}
  failures=0;
  if(req+n-end!=len||memchr(end,0,len))FAIL(400);
  int code=!strcmp(end,"read")?200:modify(end);
  if(code!=200)FAIL(code);
  int bytes=state();reply(fd,200,out,bytes,0);return;
 }
}
static int addr(int fd,struct in_addr *a,struct in_addr *mask){
 struct ifreq nic={0};strcpy(nic.ifr_name,"wlan0");
 if(ioctl(fd,SIOCGIFADDR,&nic))return 0;
 *a=((struct sockaddr_in*)&nic.ifr_addr)->sin_addr;
 if(ioctl(fd,SIOCGIFNETMASK,&nic))return 0;
 *mask=((struct sockaddr_in*)&nic.ifr_netmask)->sin_addr;
 return mask->s_addr!=0;
}
int main(void){
 signal(SIGPIPE,SIG_IGN);
#ifdef CLOCK_USB
 page_size=load("/var/upgrade/desk-clock-standalone/index.html",page,sizeof(page));
#else
 page_size=load(ROOT "index.html",page,sizeof(page));
#endif
 if(page_size<=0||page_size==sizeof(page))return 1;
 if(load(PINFILE,pin,9)!=8){
  unsigned u;if(load("/dev/urandom",&u,4)!=4)return 2;
  snprintf(pin,sizeof(pin),"%08u",u%100000000u);if(!save(PINFILE,pin,8))return 3;
 }
 if(number(pin,99999999)<0)return 4;
 serial=(int)time(0);
 refresh();
 for(;;){
  int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0){sleep(3);continue;}
  int opt=1;setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt));
  struct sockaddr_in local={.sin_family=AF_INET,.sin_port=htons(PORT)};struct in_addr mask;
  if(!addr(fd,&local.sin_addr,&mask)||bind(fd,(void*)&local,sizeof(local))||listen(fd,6)){
   close(fd);sleep(3);continue;
  }
  inet_ntop(AF_INET,&local.sin_addr,ip,sizeof(ip));
  char address[36];int size=snprintf(address,sizeof(address),"%s:%d",ip,PORT);
  save(ADDRESS,address,size);
  for(;;){
   fd_set rd;FD_ZERO(&rd);FD_SET(fd,&rd);struct timeval tv={5,0};
   int q=select(fd+1,&rd,0,0,&tv);struct in_addr current;
   if(q<0||!addr(fd,&current,&mask)||current.s_addr!=local.sin_addr.s_addr)break;
   if(q==0)continue;
   struct sockaddr_in peer;socklen_t z=sizeof(peer);
   int client=accept(fd,(void*)&peer,&z);
   if(client>=0){if(!((peer.sin_addr.s_addr^local.sin_addr.s_addr)&mask.s_addr))serve(client);close(client);}
  }
  unlink(ADDRESS);close(fd);sleep(1);
 }
}
