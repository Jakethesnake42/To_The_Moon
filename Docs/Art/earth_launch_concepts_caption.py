# Captions the concept renders from earth_launch_concepts.html into Docs/Art/*_Concept.png (+ _Gray). Claude, 18 Dec 2026.
import sys
from PIL import Image, ImageDraw, ImageFont, ImageOps
F="/home/user/to_the_moon/Art/UI/Fonts/"
T=ImageFont.truetype(F+"Righteous-Regular.ttf",34); S=ImageFont.truetype(F+"Nunito-Variable.ttf",19); L=ImageFont.truetype(F+"Righteous-Regular.ttf",24)
INK=(27,27,31); CREAM=(244,234,213); ORANGE=(255,122,47)
def bar(im,title,sub):
    W,H=im.size; out=Image.new("RGB",(W,H+84),CREAM); out.paste(im,(0,84)); d=ImageDraw.Draw(out)
    d.rectangle([0,76,W,84],fill=ORANGE); d.text((24,10),title,font=T,fill=INK); d.text((26,50),sub,font=S,fill=INK); return out
def label(im,xy,text):
    d=ImageDraw.Draw(im); x,y=xy; w=d.textlength(text,font=L)
    d.rounded_rectangle([x,y,x+w+24,y+40],radius=10,fill=CREAM); d.text((x+12,y+6),text,font=L,fill=INK)
c="/tmp/concept/"; o="/home/user/to_the_moon/Docs/Art/"
def save(im,name):
    im.save(o+name+".png"); ImageOps.grayscale(im).save(o+name+"_Gray.png")
save(bar(Image.open(c+"out_field.png"),"Gibby Field: the Earth boarding station (concept)",
  "Sunny day, low poly. The ship waits tail-in at Gate 3; the blue diamond line leads the pilot to the runway. Trees and hills ring the field."),"EarthLaunch_Field_Concept")
s=Image.new("RGB",(1600,900))
names=[("roll","1  TAKEOFF ROLL"),("climb","2  ROTATE AND CLIMB"),("punch","3  CLOUD PUNCH (the hand-off)"),("space","4  ABOVE THE SKY: CRUISE")]
for i,(n,t) in enumerate(names):
    im=Image.open(c+f"out_ascent-{n}.png"); label(im,(14,14),t); s.paste(im,((i%2)*800,(i//2)*450))
d=ImageDraw.Draw(s); d.line([800,0,800,900],fill=CREAM,width=4); d.line([0,450,1600,450],fill=CREAM,width=4)
save(bar(s,"Ground to space with no loading screen (concept)","One level, one continuous climb: the world moves around the still ship, the cloud deck hides the swap, the sky fades to Deep Space."),"EarthLaunch_Ascent_Concept")
save(bar(Image.open(c+"out_dome.png"),"Gibby's Orbital Depot: the glass dome terminal (concept)",
  "The ship backs into the collar; a glass gangway leads under a chrome-ribbed dome. Info pylon, flip boards, egg chairs, three concourse arches."),"DomeTerminal_Exterior_Concept")
save(bar(Image.open(c+"out_domein.png"),"Under the dome: the concourse (concept)",
  "Earth hangs over the glass. Walnut and chrome info pylon with the atom, teal ring floor with boomerangs. One pane is painted (PANE 14 ON BACKORDER)."),"DomeTerminal_Interior_Concept")
