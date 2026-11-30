"""Draw the A500 picture for the cores screen (258 x 108), laid out from a
top-down photo of a real A500 (coordinates are in that photo's 1600-wide
pixels), with a slight tilt so it fits the wide picture. No logos."""
import sys
from PIL import Image, ImageDraw
S=4; W,H=258,108
# colours on the Next's 9-bit grid, so nothing shifts when it is converted
BODY=(219,219,182); RIB=(182,182,146); STEP=(146,146,109); LIP=(182,182,146)
WELL=(36,36,36)
KC=(255,255,219); KC_SH=(182,182,146); KG=(182,182,182); KG_SH=(109,109,109)

def proj(X,Y):
    t=(Y-190)/875
    return ((129+(X-800)*0.162*(0.93+0.07*t))*S, (4+(Y-190)*0.0965)*S)

im=Image.new("RGB",(W*S,H*S),(36,36,109)); d=ImageDraw.Draw(im)
d.rectangle([0,81*S,W*S,H*S],fill=(0,0,72))
poly=lambda pts,c: d.polygon([proj(*p) for p in pts],fill=c)
def rect(x0,y0,x1,y1,c): poly([(x0,y0),(x1,y0),(x1,y1),(x0,y1)],c)

# shadow and front lip
x0,y0=proj(70,1065); x1,_=proj(1530,1065)
d.polygon([(x0+3*S,y0+5*S),(x1-3*S,y0+5*S),(x1-8*S,y0+10*S),(x0+8*S,y0+10*S)],fill=(0,0,40))
rect(70,1065,1530,1110,LIP)
# rear: comb of ribs along the back edge, then the raised section with slats
rect(175,190,1420,245,BODY)
for x in range(175,1420,24): rect(x,190,x+11,245,RIB)
poly([(115,245),(1415,245),(1440,330),(1440,515),(115,515)],BODY)
for i in range(5):
    y=264+i*22; rect(145,y,1415,y+11,RIB)   # nine on the real one; five fit here
    for gx in range(250,930,86): rect(gx,y,gx+12,y+11,BODY)   # the left part is in short lengths
# keyboard deck, with the step down from the raised section
rect(70,515,1530,1065,BODY)
rect(115,505,1440,522,STEP)
# LEDs: power and drive
rect(1392,594,1446,610,(255,0,0)); rect(1392,620,1446,634,(146,0,0))


# pixel letters for the embossed name (drawn after the picture is shrunk)
GLYPH={"N":["10001","11001","11001","10101","10011","10011","10001"],
       "E":["11111","10000","10000","11110","10000","10000","11111"],
       "X":["10001","10001","01010","00100","01010","10001","10001"],
       "T":["11111","00100","00100","00100","00100","00100","00100"]}
def emboss_px(img,text,cx,y,hi,sh):
    w=len(text)*7-2; x0=round(cx-w/2); dd=ImageDraw.Draw(img)
    for pass_,col,o in ((0,sh,1),(1,hi,0)):
        for i,ch in enumerate(text):
            for r,line in enumerate(GLYPH[ch]):
                for c,b in enumerate(line):
                    if b=="1":
                        x=x0+i*7+c*1+o; dd.rectangle([x,y+r+o,x+(1 if c<4 else 0),y+r+o],fill=col) if False else dd.point((x,y+r+o),fill=col)

def key(x0,y0,x1,y1,grey=False):
    top,sh=(KG,KG_SH) if grey else (KC,KC_SH)
    rect(x0,y0,x1,y1,sh)
    rect(x0+3,y0,x1-3,y1-12,top)

# function keys in their frames
rect(78,592,159,664,WELL); key(82,596,155,660,True)
rect(174,592,576,664,WELL)
for i in range(5): key(180+i*78,596,252+i*78,660,True)
rect(596,592,966,664,WELL)
for i in range(5): key(602+i*72,596,668+i*72,660,True)
# main block
rect(62,666,1034,1012,WELL)
R=[674,737,799,861,923]; h=58; p=60.6
def row(y,keys):
    for x0,x1,g in keys: key(x0,y,x1,y+h,g)
row(R[0],[(74,170,1)]+[(175+i*p,175+i*p+57,0) for i in range(13)]+[(968,1026,1)])
row(R[1],[(78,200,1)]+[(205+i*p,205+i*p+57,0) for i in range(12)])
key(940,R[1],1030,R[2]+h,True)     # return, two rows
row(R[2],[(68,145,1),(150,215,1)]+[(220+i*p,220+i*p+57,0) for i in range(11)])
row(R[3],[(64,240,1)]+[(245+i*p,245+i*p+57,0) for i in range(10)]+[(872,1030,1)])
row(R[4],[(100,186,1),(190,270,1),(275,840,0),(846,915,1),(920,996,1)])
# Del/Help, cursor keys
rect(1042,666,1232,740,WELL); key(1046,670,1136,735,True); key(1140,670,1228,735,True)
rect(1109,786,1179,856,WELL); key(1113,790,1175,850,False)
rect(1056,848,1249,916,WELL)
for i in range(3): key(1060+i*62,852,1120+i*62,912,False)
# keypad
rect(1243,664,1493,974,WELL)
KX=[1251,1311,1371,1431]; KY=[670,730,790,850,910]; kw=56; kh=56
for c in range(4): key(KX[c],KY[0],KX[c]+kw,KY[0]+kh,True)
for r in (1,2,3):
    for c in range(3): key(KX[c],KY[r],KX[c]+kw,KY[r]+kh,False)
key(KX[3],KY[1],KX[3]+kw,KY[1]+kh,True); key(KX[3],KY[2],KX[3]+kw,KY[2]+kh,True)
key(KX[3],KY[3],KX[3]+kw,KY[4]+kh,True)          # enter, two rows
key(KX[0],KY[4],KX[1]+kw,KY[4]+kh,False); key(KX[2],KY[4],KX[2]+kw,KY[4]+kh,False)

out=im.resize((W,H),Image.BOX).quantize(colors=64,dither=Image.Dither.NONE).convert('RGB')
cx,cy=proj(1265, 445)
emboss_px(out,'NEXT',cx/S,round(cy/S)-3,(255, 255, 219),(146, 146, 109))   # where the real one says AMIGA
out.save(sys.argv[1])
