from pathlib import Path
import re,json,sys,subprocess,gzip,hashlib
d=Path(__file__).resolve().parent
tmp=Path(sys.argv[1]).resolve()
desk=d.parents[1]
deps=Path(sys.argv[3]).resolve()
provs,rows=json.loads((d/'catalog.json').read_text('utf8'))
assert len({r[1] for r in rows})==len(rows)
(d/'national.h').write_text('''#pragma once
#define WEATHER_CITY_PREF "/var/upgrade/desk-clock-city"
struct weather_city { const char *name,*latitude,*longitude; int region; };
static const struct weather_city weather_cities[]={
'''+''.join('{"%s","%s","%s",%d},\n'%(n,a,b,i) for i,n,a,b,_ in rows)+'''};
enum {WEATHER_CITY_COUNT=sizeof(weather_cities)/sizeof(*weather_cities)};
static const char *const provinces[]={'''+','.join(json.dumps(p,ensure_ascii=False) for p in provs)+'''};
enum {PROVINCES=sizeof(provinces)/sizeof(*provinces)};
static int parse_pref(const char *b,int size,int count){
 if(size<2||size>5||b[size-1]!='\\n')return -1;
 int x=0;
 for(int i=0;i<size-1;i++){
  if(b[i]<'0'||b[i]>'9')return -1;
  x=10*x+b[i]-'0';
 }
 return x<count?x:-1;
}
''',encoding='utf8')
src=(desk/'main.c').read_text('utf8').replace('"weather_cities.h"','"national.h"')
i=src.index('    char value[3];',src.index('static int read_home_city'))
j=src.index('\n}',i)
src=src[:i]+'''    char value[8];
    int size=read(fd,value,sizeof(value));
    close(fd);
    return parse_pref(value,size,WEATHER_CITY_COUNT);'''+src[j:]
src=src.replace('#include "national.h"','#include "national.h"\n#define BUILD_WEATHER\n#include "forecast.h"')
src=src.replace('&current=temperature_2m,weather_code",','&current=temperature_2m,weather_code&daily=weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max&forecast_days=3&timezone=Asia%%2FShanghai",')
src=src.replace('if (use_home_city && read_home_city() != selected) continue;', '''if(rc!=0){
            snprintf(path,sizeof(path),"/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m,weather_code",lat,lon);
            rc=request_weather(path,buf,8192,&resolver);
        }
        if (use_home_city && read_home_city() != selected) continue;
        if(use_home_city&&rc==0)forecast(buf,selected);''')
(tmp/'weather.c').write_text(src,'utf8')
subprocess.run([Path(sys.argv[2]),'cc','-target','arm-linux-musleabi','-mcpu=cortex_a5','-Os','-s','-static','-pthread','-DDESK_SINGLE_HOME','-DDESK_WEATHER_DOH','-I'+str(d),'-I'+str(desk),'-I'+str(deps/'lib/mbedtls/include'),'-o',tmp/'weather-arm',tmp/'weather.c',desk/'weather_doh.c',desk/'key_lights.c',*[deps/'lib_sf'/('lib'+lib+'.a') for lib in ('mbedtls','mbedx509','mbedcrypto')],'-lm'],check=True)
binary=(tmp/'weather-arm').read_bytes()
gz=gzip.compress(binary,mtime=0)
(d/'weather.gz').write_bytes(gz)
print(len(binary),hashlib.md5(binary).hexdigest(),len(gz))
