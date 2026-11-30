"""Draw the A1200 picture for the cores screen (258 x 108), laid out from a
top-down photo of a real A1200 (coordinates are in that photo's 1600-wide
pixels), with a slight tilt so it fits the wide picture. No logos."""
import sys
from PIL import Image, ImageDraw
S=4; W,H=258,108
# colours on the Next's 9-bit grid, so nothing shifts when it is converted
BODY=(219,219,219); BODY_HI=(219,219,219); BODY_SH=(146,146,146); LIP=(182,182,182)
SLOT=(146,146,146); WELL=(73,73,73)
KW=(255,255,255); KW_SH=(182,182,182); KG=(146,146,146); KG_SH=(109,109,109)

def proj(X,Y):
    t=(Y-90)/840
    return ((129+(X-800)*0.152*(0.93+0.07*t))*S, (5+(Y-90)*0.097)*S)

im=Image.new("RGB",(W*S,H*S),(36,36,109)); d=ImageDraw.Draw(im)
d.rectangle([0,81*S,W*S,H*S],fill=(0,0,72))
poly=lambda pts,c: d.polygon([proj(*p) for p in pts],fill=c)
def rect(x0,y0,x1,y1,c): poly([(x0,y0),(x1,y0),(x1,y1),(x0,y1)],c)

# shadow, front lip, top
x0,y0=proj(0,930); x1,_=proj(1600,930)
d.polygon([(x0+3*S,y0+6*S),(x1-3*S,y0+6*S),(x1-8*S,y0+11*S),(x0+8*S,y0+11*S)],fill=(0,0,40))
rect(0,930,1600,980,LIP)
rect(0,90,1600,930,BODY)
# raised rear section with eight vent slots, then the step down
rect(0,90,1600,270,BODY_HI)
for i in range(6):
    y=118+i*21; rect(42,y,1470,y+10,SLOT)   # eight on the real one; six fit here
rect(25,270,1600,288,BODY_SH)
rect(0,288,1600,296,BODY_HI)
# blank badge (no logo), three LEDs
rect(52,302,222,352,BODY_SH); rect(58,307,216,347,(255,255,255))   # blank badge with its frame
for i,c in enumerate([(60,60,60),(60,60,60),(40,200,40)]):
    y=362+i*25; rect(1378,y,1422,y+9,c)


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
    top,sh=(KG,KG_SH) if grey else (KW,KW_SH)
    rect(x0,y0,x1,y1,sh)
    rect(x0+3,y0,x1-3,y1-12,top)

# function keys in their recessed frames
rect(56,372,137,446,WELL); key(60,376,133,440,True)
for (fx0,fx1,k0) in [(150,556,155),(572,950,577)]:
    rect(fx0,370,fx1,446,WELL)
    for i in range(5): key(k0+i*(79 if fx0==150 else 74),376,k0+i*(79 if fx0==150 else 74)+74 if fx0==150 else k0+i*74+70,440,True)
# main block
rect(62,458,1006,768,WELL)
R=[465,523,582,640,698]; h=55
def row(y,keys):
    for x0,x1,g in keys: key(x0,y,x1,y+h,g)
p=60.3
row(R[0],[(68,160,1)]+[(163+i*p,163+i*p+57,0) for i in range(13)]+[(948,1000,1)])
row(R[1],[(72,200,1)]+[(203+i*p,203+i*p+57,0) for i in range(12)])
key(922,R[1],1000,R[2]+h,True)     # return, two rows
row(R[2],[(72,152,1),(155,200,1)]+[(203+i*p,203+i*p+57,0) for i in range(12)])
row(R[3],[(72,190,1),(193,248,0)]+[(250+i*p,250+i*p+57,0) for i in range(10)]+[(855,1000,1)])
row(R[4],[(132,205,1),(208,285,1),(290,815,0),(820,885,1),(890,960,1)])
# Del/Help, cursor keys
rect(1026,451,1209,519,WELL); key(1030,455,1115,515,True); key(1120,455,1205,515,True)
rect(1083,566,1149,629,WELL); key(1087,570,1145,625,False)
rect(1026,624,1204,687,WELL)
for i in range(3): key(1030+i*57,628,1084+i*57,683,False)
# keypad
rect(1224,448,1466,735,WELL)
KX=[1228,1287,1345,1403]; KY=[452,510,568,625,683]; kw=56; kh=53
for c in range(4): key(KX[c],KY[0],KX[c]+kw,KY[0]+kh,True)
for r in (1,2,3):
    for c in range(3): key(KX[c],KY[r],KX[c]+kw,KY[r]+kh,False)
key(KX[3],KY[1],KX[3]+kw,KY[1]+kh,True); key(KX[3],KY[2],KX[3]+kw,KY[2]+kh,True)
key(KX[3],KY[3],KX[3]+kw,KY[4]+kh,True)          # enter, two rows
key(KX[0],KY[4],KX[1]+kw,KY[4]+kh,False); key(KX[2],KY[4],KX[2]+kw,KY[4]+kh,False)

out=im.resize((W,H),Image.BOX).quantize(colors=64,dither=Image.Dither.NONE).convert('RGB')
cx,cy=proj(1160, 395)
emboss_px(out,'NEXT',cx/S,round(cy/S)-5,(255, 255, 255),(146, 146, 146))   # where the real one says AMIGA
out.save(sys.argv[1])
