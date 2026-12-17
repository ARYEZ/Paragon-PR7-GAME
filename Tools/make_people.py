"""The wardrobe: who walks the sidewalks, which citizens are rescued, and the extra bodies of the gangs.

Writes the People, Civilians and VillainLooks entries of Config/DefaultGame.ini from the lists below. Change a colour
(red, green, blue from 0 to 1) or add a line, then run it with ordinary Python:  python Tools/make_people.py
No rebuild is needed; the game reads the settings when it starts.
"""
import os
P=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','Config','DefaultGame.ini')
raw=open(P,encoding='utf-8',newline='').read(); crlf='\r\n' in raw; lines=raw.replace('\r\n','\n').split('\n')
def a(path): return '"/Game/%s.%s"'%(path,path.split('/')[-1])
AR='ArianaCharacter/'; AN=AR+'Animations/InPlace/Locomotions/Basic/'; H=AR+'Meshes/Characters/Seperates/Hairs/SK_Hair_%d'
MU='ParagonMurdock/Characters/Heroes/Murdock/'; BE='ParagonLtBelica/Characters/Heroes/Belica/'
def col(param,c,part=None): return '(Parameter="%s",%sColor=(R=%.3f,G=%.3f,B=%.3f,A=1.000))'%(param,'Part="%s",'%part if part else '',*c)
def cloth(part,c): return [col('Color Blend %d'%i,c,part) for i in (1,2,3,4)]
TIGHTS=(.022,.022,.026)
SKIN={'fair':(.80,.80,.82),'light':(.72,.74,.79),'olive':(.60,.60,.60),'tan':(.50,.49,.49),'brown':(.33,.315,.31),'deep':(.205,.19,.185)}
HAIR={'black':((.010,.010,.010),(.035,.03,.03)),'brown':((.060,.030,.015),(.14,.07,.035)),'auburn':((.09,.025,.012),(.22,.06,.025)),'blonde':((.22,.14,.07),(.55,.38,.2)),'grey':((.2,.2,.2),(.5,.5,.5)),'dark':((.03,.018,.01),(.08,.045,.025))}
EYE={'black':(.06,.035,.02),'brown':(.12,.06,.03),'auburn':(.08,.16,.07),'blonde':(.1,.2,.35),'grey':(.2,.24,.28),'dark':(.1,.05,.03)}
def ariana(name,kind,hair,hc,skin,top,bottom,shoes=(.05,.05,.055),tights=TIGHTS):
    c=[]
    if kind=='C':
        c+=cloth('Shirt2',top)+cloth('ShortPant',bottom)+cloth('Legging2',tights)+cloth('Shoes1',shoes); hide=['LegBelt']; mesh='SK_Ariana_C'
    else:
        c+=cloth('Shirt1',top)+cloth('Dress',bottom)+cloth('Legging1',tights)+cloth('LeatherShoes',shoes); hide=['Cravat']; mesh='SK_Ariana_B'
    c+=cloth('Gloves',(.10,.07,.05) if kind=='C' else (.04,.04,.045))
    root,tip=HAIR[hc]
    c+=[col('RootColor',root),col('TipColor',tip),col('Iris Color',EYE[hc]),col('BaseColorMul',SKIN[skin],'HeadSkin'),col('BaseColorMul',tights,'BodySkin')]
    idle='Anim_Idle%d'%(1+len(name)%2)
    return '(Name="%s",Mesh=%s,Extras=(%s),ExtraSocket="HAIR",HideParts=(%s),IdleAnim=%s,WalkAnim=%s,MoveAnim=%s,Colors=(%s))'%(name,a(AR+'Meshes/Characters/Combines/'+mesh),a(H%hair),','.join('"%s"'%h for h in hide),a(AN+idle),a(AN+'Anim_Walk'),a(AN+'Anim_Run'),','.join(c))
W=[
 ariana('Charcoal jumper','C',2,'brown','light',(.10,.10,.11),(.03,.035,.06)),
 ariana('White blouse','B',5,'dark','olive',(.80,.80,.78),(.10,.10,.12)),
 ariana('Navy jumper','C',3,'black','deep',(.035,.06,.14),(.10,.09,.08)),
 ariana('Blue blouse','B',2,'blonde','fair',(.30,.44,.62),(.06,.07,.12)),
 ariana('Camel jumper','C',5,'auburn','fair',(.42,.27,.13),(.05,.04,.035)),
 ariana('Wine blouse','B',3,'black','brown',(.28,.035,.06),(.05,.05,.055)),
 ariana('Forest jumper','C',1,'brown','tan',(.05,.13,.07),(.06,.05,.04)),
 ariana('Grey blouse','B',5,'grey','light',(.38,.40,.42),(.16,.16,.18)),
 ariana('Cream jumper','C',2,'black','brown',(.62,.57,.46),(.12,.08,.05)),
 ariana('Black blouse','B',2,'auburn','light',(.045,.045,.05),(.22,.20,.18)),
 ariana('Rust jumper','C',3,'dark','olive',(.36,.11,.04),(.04,.05,.08)),
 ariana('Teal blouse','B',3,'dark','deep',(.04,.24,.25),(.07,.07,.075)),
 '(Name="Officer on the beat",Mesh=%s,HideBones=("gun","shotgun_base"),IdleAnim=%s,WalkAnim=%s,MoveAnim=%s)'%(a(MU+'Meshes/Murdock'),a(MU+'Animations/Idle'),a(MU+'Animations/Walk_Fwd'),a(MU+'Animations/Jog_Fwd')),
]
def citizen(line,names):
    return '+Civilians='+line.replace('",Mesh=','",Names=(%s),Mesh='%','.join('"%s"'%n for n in names),1)
C={'Mustard jumper':citizen(ariana('Mustard jumper','C',5,'auburn','fair',(.60,.34,.06),(.06,.07,.13)),['Mina Calder']),
 'Plum jumper':citizen(ariana('Plum blouse','B',3,'black','deep',(.24,.05,.20),(.06,.06,.065)),['Councilwoman Adaeze Roth','Isolde Marrow'])}
SUIT='+Civilians=(Name="Survey suit",Names=("Tomas Edevane"),Mesh=%s,HideBones=("weapon","weapon_l","pistol"),IdleAnim=%s,MoveAnim=%s,Scale=1.0)'%(a(BE+'Skins/Biohazard/Meshes/Belica_Biohazard'),a(BE+'Animations/Idle_Relaxed'),a(BE+'Animations/Jog_Fwd'))
def seqs(b,names): return '('+','.join(a(b+'Animations/'+n) for n in names)+')'
def villain(name,kind,b,mesh,scale,attacks,hits,deaths,stun,knock,muzzle,colors=(),idle='Idle'):
    return '+VillainLooks=(Name="%s",Kind="%s",Visual=(Mesh=%s,AnimClass=None,Scale=%.2f,YawOffset=-90.0,ZOffset=0.0,MuzzleSocket="%s",Colors=(%s),IdleAnim=%s,MoveAnim=%s,AttackAnim=%s,DeathAnim=%s,AttackAnims=%s,HitAnims=%s,DeathAnims=%s,StunAnim=%s,KnockAnim=%s))'%(name,kind,a(b+mesh),scale,muzzle,','.join(colors),a(b+'Animations/'+idle),a(b+'Animations/Jog_Fwd'),a(b+'Animations/'+attacks[0]),a(b+'Animations/'+deaths[0]),seqs(b,attacks),seqs(b,hits),seqs(b,deaths),a(b+'Animations/'+stun),a(b+'Animations/'+knock))
MH=['HitReact_Fwd','HitReact_Bwd','HitReact_Left','HitReact_Right']; MD=['Death_Fwd','Death_Bwd']
BH=['HitReact_Front','HitReact_Back','HitReact_Left','HitReact_Right']; BD=['Death_A','Death_B']
RUST=[col('METAL MAIN COLOR',(1.5,.42,.16)),col('FACE MASK TINT',(3.,.5,.15)),col('PrimaryArmorColor',(.16,.05,.02))]
V=[
 villain('Scrap Rifleman','ScrapRanged',MU,'Skins/Tier2/Merc/Meshes/Murdock_Merc',.93,['Fire_Fast'],MH,MD,'Stunned_Loop','Knockback_Bwd','Muzzle_01'),
 villain('Scrap Saboteur','ScrapRanged',BE,'Skins/HeavyArmor/Meshes/Belica_HeavyArmor',1.0,['Primary_Fire_Med','Primary_Fire_Fast'],BH,BD,'Stun_Loop','KnockBack_Front','Muzzle_01',RUST,'Idle_Relaxed'),
 villain('Scrap Redface','ScrapLieutenant',MU,'Skins/Tier2/Corrupt/Meshes/Murdock_Corrupt',1.08,['SpreadShot'],MH,MD,'Stunned_Loop','Knockback_Bwd','Muzzle_01'),
 villain('Gilt Sentinel','GiltRanged',BE,'Skins/HeavyArmor/Meshes/Belica_HeavyArmor',1.02,['Primary_Fire_Med','Primary_Fire_Fast'],BH,BD,'Stun_Loop','KnockBack_Front','Muzzle_01',(),'Idle_Relaxed'),
 villain('Gilt Shogun','GiltLieutenant',MU,'Skins/Tier_1_5/Shogun/Meshes/Murdock_Shogun_GDC',1.08,['SpreadShot'],MH,MD,'Stunned_Loop','Knockback_Bwd','Muzzle_01'),
]
out=[]; done=False
for l in lines:
    if l.startswith('+VillainLooks='): continue
    if l.startswith('+Civilians=(Name="Survey suit"'): continue
    for k,v in C.items():
        if l.startswith('+Civilians=(Name="%s"'%k) or l.startswith('+Civilians=(Name="Plum blouse"') and k.startswith('Plum'): l=v
    l=l.replace('"Professor Wen Halloran","Tomas Edevane"','"Professor Wen Halloran"')
    if l.startswith('+BossLooks=(') and not any(x.startswith('+Civilians=(Name="Survey suit"') for x in out): out.append(SUIT)
    if l.startswith('RiftContact='): l=l.replace('Skins/Everfrost/Meshes/Belica_Everfrost.Belica_Everfrost','Skins/PolarStrike/Meshes/Belica_PolarStrike.Belica_PolarStrike')
    if l.startswith('CityLife='):
        i=l.index('People=('); d=0
        for j in range(i+7,len(l)):
            d+= (l[j]=='(')-(l[j]==')')
            if d==0: break
        l=l[:i]+'People=('+','.join(W)+')'+l[j+1:]
    if l.startswith('MeleeMinion=') and not done: out+=V; done=True
    out.append(l)
t='\n'.join(out)
open(P,'w',encoding='utf-8',newline='').write(t.replace('\n','\r\n') if crlf else t)
print(len(W),'people',len(V),'villain looks')
