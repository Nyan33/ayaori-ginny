# SPDX-License-Identifier: GPL-3.0-only
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent.resolve()))
from forge import *

plastic=mat("Obsidian ABS","1d2027",.47,.05,.065)
lower=mat("Charcoal moulding","2d323d",.45,.09,.05)
plate=mat("Midnight platter","13161b",.4,.04,.05)
smoke=mat("Headphone grey","434653",.34,.4)
lacquer=mat("Lathe polish","292e37",.24,.24,.035)
gold=mat("Champagne trim","cfad6a",.32,.68)
cyan=mat("Glacier inlay","67eee0",.34,.2,0,.24)
silver=mat("Palladium ink","d8dfe3",.39,.38,0,.025)
needle=mat("Ice pointer","8afff4",.23,.04,0,.45)
power=mat("Indicator","89fff9",.2,.06,0,2.1)
cap=mat("Graphite anodized cap","333843",.42,.37,.025)

box('Underside',600,260,-40,1120,437,41,57,lower,bevel=10)
box('Satin waist',600,260,-29,1130,447,17,58,void,bevel=5)
box('Shell',600,260,0,1140,462,33,58,plastic,bevel=10)
box('Control recess',843,260,1,462,402,4,34,void,bevel=2)
box('Raised controls',843,260,3,452,394,4,31,lower,bevel=1.6)
box("Panel split",843,260,3.8,415,2,1.4,.8,plastic)
box("Panel split",843,260,3.8,2,353,1.4,.8,plastic)
for x in [80,1119]:
    for j in range(25):
        box("Cooling slit",x,114+12.1*j,.9,45,7,2,3,void,'Cooling',.8)
        box("Louvre",x,117+12.1*j,1.35,40,1.6,1.4,.7,smoke,'Cooling',.45)

cx=347
disc('Wheel foot',cx,260,5,226,11,void,b=4)
disc('Shoulder',cx,260,11,219,10,smoke,b=4)
disc('Turned ring',cx,260,15,212,7,plate,b=2.8)
for i in range(9):ring("Lathe groove",cx,260,15.2,188+2.7*i,.75,lacquer)
ring('Amber piping',cx,260,15.6,183,1.75,gold)
disc("Inlay",cx,260,16,179,4,plastic,b=1.5)
for j in range(4):
    box("Index bars",cx-54+j*36,106,17,23,3,1,.6,steelDark,'Lettering')
text("Ayaori",cx,142,17,26,silver,spacing=1.18)
slot(cx,218,17,394,97,smoke,cyan)
text("Pure carrier",cx,222,31,27,warm,studio)
text("Ginny",cx,310,17.4,52,silver,font="NotoSansDisplay-BoldItalic",spacing=1.04,width=213)
key(cx-58,389,17,31,red,True)
key(cx+58,389,17,31,smoke,False)
disc('Lens socket',cx,389,18,8,2,void)
disc('Ready',cx,389,20,5,2,power)
for x,y in [(85,76),(1116,76),(85,443),(1116,443)]:screw(x,y,.5)
for x,y,turn,title,value in [
    (732,157,76,'OUTPUT','78 %'),(954,157,135,'ALGORITHM','7'),
    (732,352,-135,'FEEDBACK','0'),(954,352,-135,'STEPS','OFF')]:
    dial(x,y,3.6,48,turn,silver,cap,needle,True)
    text(title,x,y-75,4.7,14,silver,studio,spacing=1.13)
    text(value,x,y+76,4.7,19,cyan,studio)
finish("Ginny")
