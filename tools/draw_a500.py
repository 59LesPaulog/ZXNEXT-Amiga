"""Draw the A500 picture for the cores screen (258 x 108), laid out from a
straight-on photo of a real A500 (coordinates are in that photo's 1600 x
1200 pixels), with a slight tilt so it fits the wide picture. No logos."""
import sys
from PIL import Image, ImageDraw
S=4; W,H=258,108
# colours on the Next's 9-bit grid, so nothing shifts when it is converted
BODY=(219,219,182); RIB=(182,182,146); STEP=(146,146,109); LIP=(182,182,146)
WELL=(36,36,36)
KC=(255,255,219); KC_SH=(182,182,146); KG=(182,182,182); KG_SH=(109,109,109)

def proj(X,Y):
    t=(Y-185)/875
    return ((129+(X-763)*0.165*(0.93+0.07*t))*S, (4+(Y-185)*0.0965)*S)

im=Image.new("RGB",(W*S,H*S),(36,36,109)); d=ImageDraw.Draw(im)
d.rectangle([0,81*S,W*S,H*S],fill=(0,0,72))
poly=lambda pts,c: d.polygon([proj(*p) for p in pts],fill=c)
def rect(x0,y0,x1,y1,c): poly([(x0,y0),(x1,y0),(x1,y1),(x0,y1)],c)

# shadow and front lip
x0,y0=proj(68,1035); x1,_=proj(1458,1035)
d.polygon([(x0+3*S,y0+5*S),(x1-3*S,y0+5*S),(x1-8*S,y0+10*S),(x0+8*S,y0+10*S)],fill=(0,0,40))
rect(68,1035,1458,1062,LIP)
# rear: comb of ribs along the back edge
for x in range(185,1385,22): rect(x,185,x+11,245,RIB)
for x in range(196,1385,22): rect(x,185,x+11,245,BODY)
# raised section with slats; the right end widens below the slats
poly([(128,245),(1385,245),(1385,400),(1440,405),(1440,515),(120,515),(120,395)],BODY)
for i in range(5):
    y=272+i*23; rect(160,y,1355,y+11,RIB)   # nine on the real one; five fit here
    for gx in range(245,930,85): rect(gx,y,gx+12,y+11,BODY)   # the left part is in short lengths
# keyboard deck, with the step down from the raised section
rect(68,515,1458,1035,BODY)
rect(100,508,1455,522,STEP)
# LEDs: power (on) and drive
rect(1342,600,1388,612,(255,0,0)); rect(1342,624,1388,636,(146,0,0))

def key(x0,y0,x1,y1,grey=False):
    top,sh=(KG,KG_SH) if grey else (KC,KC_SH)
    rect(x0,y0,x1,y1,sh)
    rect(x0+3,y0,x1-3,y1-11,top)

# function keys in their frames
rect(106,587,176,653,WELL); key(111,592,171,648,True)
rect(191,587,547,653,WELL)
for i in range(5): key(197+i*69.5,592,261+i*69.5,648,True)
rect(564,587,914,653,WELL)
for i in range(5): key(570+i*69,592,634+i*69,648,True)
# main block, in key units across 15 units
rect(102,671,972,963,WELL)
u=57.1; X=lambda n: 108+n*u
R=[678,734,790,846,903]; h=52
def k(a,b,r,g): key(X(a)+1,R[r],X(b)-2,R[r]+h,g)
key(110,R[0],187,R[0]+h,True)
for i in range(13): key(190+i*55,R[0],242+i*55,R[0]+h,False)
key(912,R[0],965,R[0]+h,True)
k(0,1.5,1,1); [k(1.5+i,2.5+i,1,0) for i in range(12)]
k(0,1,2,1); k(1,2,2,1); [k(2+i,3+i,2,0) for i in range(11)]
key(X(13.5)+1,R[1],X(15)-2,R[2]+h,True); key(X(13)+1,R[2],X(14)-2,R[2]+h,True)   # return
k(0,2.4,3,1); [k(2.4+i,3.4+i,3,0) for i in range(10)]; k(12.4,15,3,1)
key(140,R[4],200,R[4]+h,True); key(205,R[4],265,R[4]+h,True); key(270,R[4],785,R[4]+h,False)
key(790,R[4],850,R[4]+h,True); key(855,R[4],930,R[4]+h,True)
# Del/Help, cursor keys
rect(987,671,1167,736,WELL); key(992,676,1072,730,True); key(1078,676,1162,730,True)
rect(1048,782,1115,847,WELL); key(1053,787,1110,842,False)
rect(994,841,1173,905,WELL)
for i in range(3): key(999+i*58,846,1053+i*58,900,False)
# keypad
rect(1188,671,1429,963,WELL)
KX=[1194,1252,1310,1368]; KY=[678,735,791,848,905]; kw=55; kh=52
for c in range(4): key(KX[c],KY[0],KX[c]+kw,KY[0]+kh,True)
for r in (1,2,3):
    for c in range(3): key(KX[c],KY[r],KX[c]+kw,KY[r]+kh,False)
key(KX[3],KY[1],KX[3]+kw,KY[1]+kh,True); key(KX[3],KY[2],KX[3]+kw,KY[2]+kh,True)
key(KX[3],KY[3],KX[3]+kw,KY[4]+kh,True)          # enter, two rows
key(KX[0],KY[4],KX[1]+kw,KY[4]+kh,False); key(KX[2],KY[4],KX[2]+kw,KY[4]+kh,False)

im.resize((W,H),Image.BOX).quantize(colors=64,dither=Image.Dither.NONE).convert('RGB').save(sys.argv[1])
