"""Create the offline preset list from QWeather LocationList v202506200, coordinates only.
Usage: python catalog.py path/to/China-City-List-latest.csv. Keep existing IDs stable when updating.
"""
import sys,csv,re,collections,json
from pathlib import Path
d=Path(__file__).resolve().parent
provs='广东 北京 上海 天津 重庆 浙江 江苏 山东 福建 四川 湖北 湖南 河南 河北 安徽 江西 山西 陕西 辽宁 吉林 黑龙江 内蒙古 广西 云南 贵州 海南 甘肃 青海 宁夏 新疆 西藏 香港 澳门 台湾'.split()
capitals='广州 北京 上海 天津 重庆 杭州 南京 济南 福州 成都 武汉 长沙 郑州 石家庄 合肥 南昌 太原 西安 沈阳 长春 哈尔滨 呼和浩特 南宁 昆明 贵阳 海口 兰州 西宁 银川 乌鲁木齐 拉萨 香港 澳门 台北'.split()
extra=set('义乌 昆山 常熟 张家港 江阴 宜兴 太仓 海宁 慈溪 余姚 温岭 乐清 瑞安 桐乡 诸暨 永康 东阳 安吉 德清 淳安 临海 绍兴 顺德 南海 潮阳 普宁 台山 开平 惠东 虎门 增城 番禺 从化 花都 盐田 南山 宝安 龙岗 龙华 西昌 康定 马尔康 都江堰 峨眉山 九寨沟 稻城 腾冲 瑞丽 大理 香格里拉 景洪 芒市 丽江 福清 晋江 石狮 南安 平潭 武夷山 沙县 库尔勒 博乐 伊宁 阿图什 吉首 恩施 凯里 兴义 都匀 延吉 合作 满洲里 二连浩特 海拉尔 乌兰浩特 锡林浩特 漠河 加格达奇 海城 丹东 延庆 通州 浦东 闵行 松江 青浦 万州 涪陵 渝北 江津 邵东 浏阳 醴陵 醴陵 凤凰 常宁 衡阳 浏阳 宜都 丹江口 麻城 大冶 赤壁 枣阳 新郑 巩义 林州 禹州 涿州 三河 燕郊 迁安 黄骅 荣成 胶州 即墨 章丘 诸城 寿光 曲阜 滕州 平度 莱州 龙口 蓬莱 都昌 婺源 庐山 井冈山 敦煌 格尔木 德令哈 同仁 玉树 林芝 和田 拉萨 哈密 安吉 黄山 歙县 黟县 平遥 介休 华阴 神木 独山子 阿尔山 莫河'.split())
groups=collections.defaultdict(list)
with open(sys.argv[1],encoding='utf-8-sig') as f:
 next(f)
 for row in csv.DictReader(f):
  p=next(x for x in provs if row['Adm1_Name_ZH'].startswith(x))
  groups[p,row['Adm2_Name_ZH']].append(row)
entries={}
def add(p,n,r,alias=''):
 if (p,n) in entries:return
 lat,lon=r['Latitude'],r['Longitude']
 assert 3<float(lat)<55 and 73<float(lon)<136,(p,n,lat,lon)
 assert 2<=len(n)<=6,n
 entries[p,n]=[provs.index(p),n,lat,lon,alias]
for (p,full),rows in groups.items():
 n=re.sub('特别行政区$|市$|地区$|林区$','',full)
 if n.endswith('自治州') or n.endswith('自治县'):
  n=next((x for x in '西双版纳 黔东南 黔西南 巴音郭楞 博尔塔拉 克孜勒苏'.split() if n.startswith(x)),n[:2])
 if p=='青海' and n=='海南':n='海南州'
 if p!='台湾':n=n.removesuffix('县')
 r=next((a for a in rows if a['Location_Name_ZH']==n or a['Location_Name_ZH']==n+'市'),rows[0])
 if full=='宜兰县':r=next(a for a in rows if a['Location_Name_ZH']=='宜兰市')
 if full=='新北市':r=next((a for a in rows if a['Location_Name_ZH']=='板桥区'),r)
 add(p,n,r,full if not full.startswith(n) or len(full)>len(n)+1 else '')
for (p,full),rows in groups.items():
 for r in rows:
  n=r['Location_Name_ZH']
  if (p,n) in [('河北','开平'),('广西','海城')]:continue
  if n not in extra or p=='台湾':continue
  if n in ['通州','南山','龙华','宝安','盐田','龙岗','凤凰','青浦','松江','浦东','闵行'] and p not in ['北京','广东','湖南','上海']:continue
  if n=='南山' and full!='深圳市':continue
  add(p,n,r)
first=[]
for a,b,c in re.findall(r'WEATHER_CITY\("(.+?)", "(.+?)", "(.+?)"\)',(d.parents[1]/'weather_cities.def').read_text(encoding='utf8')):
 v=next(k for k in entries if k[1]==a)
 item=entries.pop(v);item[2:4]=[b,c];first.append(item)
items=first+sorted(entries.values(),key=lambda r:(r[0],r[1]!=capitals[r[0]],r[1].encode('gb18030')))
for i,p in enumerate(provs):
 names=[r[1] for r in items if r[0]==i]
 print(p,len(names),' '.join(names))
 assert capitals[i] in names
print(len(items))
(d/'catalog.json').write_text(json.dumps([provs,items],ensure_ascii=False,indent=None).replace('], [','],\n['),encoding='utf8')
