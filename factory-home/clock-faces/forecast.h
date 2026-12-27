#pragma once
struct outlook {int city,date,code[3],low[3],high[3],rain[3];};
#define THREE_DAYS "/tmp/desk-forecast"
#ifdef BUILD_WEATHER
static int series(const char *d,const char *key,int values[3],int kind){
 const char *p=strstr(d,key);
 if(!p)return 0;
 p+=strlen(key);
 for(int i=0;i<3;i++){
  while(*p==' ')p++;
  if(kind==2&&!strncmp(p,"null",4)){values[i]=-1;p+=4;}
  else {
   if(kind==1){
    if(!parse_temp(p,values+i))return 0;
   }else{
    char *e;long v=strtol(p,&e,10);
    if(e==p||v<0||v>100)return 0;
    values[i]=v;
   }
   while((*p>='0'&&*p<='9')||*p=='-'||*p=='.')p++;
  }
  if(*p++!=(i<2?',':']'))return 0;
 }
 return 1;
}
static void forecast(const char *json,int id){
 const char *d=strstr(json,"\"daily\":{"); if(!d)return;
 const char *t=strstr(d,"\"time\":[\""); int y,m,j;
 if(!t||sscanf(t+9,"%4d-%2d-%2d",&y,&m,&j)!=3||y<2000||y>2099)return;
 struct outlook v={.city=id<0?0:id,.date=y*10000+m*100+j};
 if(!series(d,"\"weather_code\":[",v.code,0)||!series(d,"\"temperature_2m_min\":[",v.low,1)||
    !series(d,"\"temperature_2m_max\":[",v.high,1)||!series(d,"\"precipitation_probability_max\":[",v.rain,2))return;
 FILE *f=fopen(THREE_DAYS ".new","wb");
 if(f){int ok=fwrite(&v,sizeof(v),1,f)==1;if(!fclose(f)&&ok)rename(THREE_DAYS ".new",THREE_DAYS);}
}
#endif
