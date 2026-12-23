"""The Last Crossing. Python 3.10+ standard library only. Text rehearsal, no Unreal dependencies."""
import json,sys
from pathlib import Path
base=Path(__file__).resolve().parent/'Data'
def load(k):return json.loads((base/(k+'.json')).read_text(encoding='utf-8'))
def group(k):
 items=load(k);d={i['id']:i for i in items}
 assert len(items)==len(d),k
 return d
N=group('nodes');L=group('lines');C=load('contract');S=group('sequences');M=group('missions')
def matches(s,req):return all(s.get(k,'unset')==v for k,v in req.items())
def available(n,s):return [e for e in N[n]['edges'] if matches(s,e['when'])]
def timed(n,s):return n in C['timerNodes'] and s.get('clock')=='timed'
def advance(n,s,e=None):
 s=dict(s)
 if e is None:
  assert timed(n,s)
  for k,v in C['expiryDefault'].items():s.setdefault(k,v)
  s['remaining']=0
  return C['timeoutTo'],s
 assert e in available(n,s)
 s.update(e['set'])
 if 'clock' in e['set']:s['remaining']=C['seconds'] if s['clock']=='timed' else None
 t=e['to']
 if n in C['timerNodes'] and t not in C['timerNodes']:s['remaining']=0
 if t=='END' or N[n]['mission']!=N[t]['mission']:s['completed']=s.get('completed',[])+[N[n]['mission']]
 return t,s
def validate():
 assert len(M)==6 and len(S)==12
 actors={a['key'] for a in load('cast')};anchors={a['key'] for a in load('anchors')}
 assert all(l['speaker'] in actors for l in L.values())
 assert all(r['line'] in L and r['anchor'] in anchors for r in load('ambient'))
 assert all(r['node'] in N for r in load('evidence'))
 assert all(n['anchor'] in anchors and (not n['sequence'] or n['sequence'] in S) for n in N.values())
 assert all(sum(p['minSec'] for p in c['cuts'])==c['targetSeconds'] and c['bindings'] for c in S.values())
 assert set(C['persistentKeys'])=={k for n in N.values() for e in n['edges'] for k in e['set']}
 seen=set();vis=set();edges=set();heard=set();ends=set();deadlines=set()
 def walk(n,s):
  state=(n,json.dumps(s,sort_keys=True))
  if state in seen:return
  seen.add(state)
  assert json.loads(state[1])==s
  if n=='END':
   assert s['completed']==C['missionIDs'] and s['arcComplete']=='yes'
   assert all(s.get(k)=='yes' for k in ['nearWeld','liveWeld','dent','invoice','witness','consent'])
   assert s['ratchet']=='returned' and ('crewTrust' in s)==(s['warningMode']=='private') and ('publicNotice' in s)==(s['warningMode']=='public')
   assert ('coldFavor' in s)==(s['priority']=='food') and ('auditCopy' in s)==(s['priority']=='record')
   ends.add(tuple(s[k] for k in ['clock','ramp','priority','warningMode']));return
  vis.add(n)
  if n=='onRamp':assert s['ramp']=='braced'
  if n=='atBus':assert s['ramp']!='braced'
  if n in ('air','wire'):assert s['consent']=='yes'
  heard.update(i for i in N[n]['lines'] if matches(s,L[i]['when']))
  opts=available(n,s);assert opts,n
  for e in opts:
   edges.add(e['id']);walk(*advance(n,s,e))
  if timed(n,s):deadlines.add(n);walk(*advance(n,s))
 walk(C['start'],{})
 assert vis==set(N) and deadlines==set(C['timerNodes'])
 assert len(edges)==sum(len(n['edges']) for n in N.values())
 assert heard=={i for n in N.values() for i in n['lines']}
 assert len(ends)==24
 print(f'PASS • {len(vis)} nodes • {len(edges)} transitions • {len(heard)} reachable scene lines • {len(L)-len(heard)} supplemental cues • {len(seen)} distinct node/state pairs • {len(deadlines)} forced expiry sites • {len(ends)} outcome/mode combinations')
 for x in sorted(ends):print(' / '.join(x))
if __name__=='__main__':
 if '--test' in sys.argv:validate();sys.exit()
 n,s=C['start'],{}
 while n!='END':
  r=N[n];print('\n',r['mission'],n,r['anchor'],'—',r['objective'])
  if r['sequence']:print('[',S[r['sequence']]['description'],']')
  for k in r['lines']:
   l=L[k]
   if matches(s,l['when']):print(l['speaker'],l['text'])
  opts=available(n,s)
  for i,e in enumerate(opts,1):print(i,e['label'])
  if timed(n,s):print('0 Simulate expiry')
  cmd=input('Choice (q quits) > ').strip().lower()
  if cmd=='q':break
  if cmd=='0' and timed(n,s):n,s=advance(n,s)
  elif cmd.isdecimal() and 1<=int(cmd)<=len(opts):n,s=advance(n,s,opts[int(cmd)-1])
 else:print(json.dumps(s,indent=2))
