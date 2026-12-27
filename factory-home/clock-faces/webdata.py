import re,json
from pathlib import Path
base=Path(__file__).parent
p=base/'index.html'
provs,rows=json.loads((base/'catalog.json').read_text('utf8'))
data=json.dumps([provs,[[i,n]+([alias] if alias else []) for i,n,_,_,alias in rows]],ensure_ascii=False,separators=(',',':'))
s=re.sub(r'/\*catalog\*/.*?/\*endcatalog\*/','/*catalog*/'+data+'/*endcatalog*/',p.read_text('utf8'))
import sys
if len(sys.argv)>1:
 cards=(Path(sys.argv[1])/'cards.json').read_text('ascii')
 s=re.sub(r'/\*cards\*/.*?/\*endcards\*/','/*cards*/'+cards+'/*endcards*/',s)
 assert cards in s
assert len(s.encode())<58000 and data in s
p.write_bytes(s.encode())
