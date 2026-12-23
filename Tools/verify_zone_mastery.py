"""Checks Config/ZoneMastery.json without Unreal: the shape of each zone's manifest and the badge rules.

The checks are the reference ones from the Zone Mastery bible (section 11), pointed at the game's own data file.
They cannot show that a plaque can be walked to or that a story can be played: the self-test does the first, and
a zone whose stories are not built keeps its lock off ("enabled": false).

    python Tools/verify_zone_mastery.py
"""
import json, pathlib, sys, random, itertools
from fractions import Fraction
path = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent / 'Config' / 'ZoneMastery.json'
data = json.loads(path.read_text(encoding='utf-8'))
assert data['schema'] == 1
assert {z['zone'] for z in data['zones']} == {'Canyon','Xenolith'}
assert len(data['zones']) == 2
for z in data['zones']:
    for k, cols in data['columns'].items():
        assert all(len(row)==len(cols) and all(row) for row in z[k])
    arcs = z['requiredArcs']
    assert z['signature'] not in arcs and z['recovery']
    assert len(z['signatureSteps']) == len(set(z['signatureSteps'])) == 6
    assert all(r[2] in arcs for r in z['files'])
    assert {r[2] for r in z['history']} == set(arcs)
    def keys(prefix, rows, col):
        ids = [prefix+'.'+row[col] for row in rows]
        assert ids and len(ids)==len(set(ids))
        return set(ids)
    groups = [keys('file',z['files'],0),
              keys('visit',z['places'],0) | keys('read',z['places'],2),
              keys('history',z['history'],0), keys('arc',[[a] for a in arcs],0)]
    assert list(map(len,groups)) == ([10,24,14,6] if z['zone']=='Canyon' else [10,24,5,4])
    required = set.union(*groups)
    def evaluate(facts):
        seals = [g <= facts for g in groups]
        pct = int(25*sum(Fraction(len(g & facts),len(g)) for g in groups))
        return all(seals),pct
    def restore(facts):
        return facts | {'history.'+r[0] for r in z['history'] if 'arc.'+r[2] in facts}
    assert evaluate(set()) == (False,0)
    for mask in itertools.product([False,True], repeat=4):
        f=set().union(*(g for g,b in zip(groups,mask) if b))
        assert evaluate(f)[0] == all(mask)
    for item in required:
        eligible,pct=evaluate((required-{item}) | {'secret','signature'})
        assert not eligible and pct < 100
    events=sorted(required-groups[2])
    for seed in range(100):
        seq=events[:]
        random.Random(seed).shuffle(seq)
        f=set()
        calls=0
        for event in seq+seq:
            was=evaluate(f)[0]
            if event.startswith('arc.'):
                # Native story order is fixed, even in mixed discovery runs.
                continue
            f=restore(f | {event})
            calls+=int(evaluate(f)[0] and not was)
        assert not calls
        ordered=iter(['arc.'+a for a in arcs])
        seq=[next(ordered) if e.startswith('arc.') else e for e in seq]
        f=set()
        for e in seq+seq:
            was=evaluate(f)[0]
            f=restore(f | {e})
            f=set(json.loads(json.dumps(sorted(f))))
            calls+=int(evaluate(f)[0] and not was)
        assert calls==1 and evaluate(f)==(True,100)
    print(z['zone'],len(required),'requirements, 16 masks and 100 mixed sequences passed')
