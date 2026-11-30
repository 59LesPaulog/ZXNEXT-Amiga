import sys
from PIL import Image, ImageDraw
S=4; W,H=258,108
BG1=(36,36,109); BG2=(0,0,72)

def machine(m):
    im=Image.new("RGB",(W*S,H*S),BG1); d=ImageDraw.Draw(im)
    d.rectangle([0,81*S,W*S,H*S],fill=BG2)
    P=lambda pts:[(x*S,y*S) for x,y in pts]
    if m=="a500":
        body=(214,206,176); side=(168,160,132); light=(232,226,200); shadow=(140,132,108)
        keyw=(236,232,214); keyg=(150,146,136); keyedge=(110,106,96)
        back_y, kb_y0, kb_y1, front_y, lip = 22, 44, 87, 90, 8
        bxl,bxr, fxl,fxr = 22,236, 8,250
        hump=(22,38)          # raised rear section
    else:
        body=(226,224,208); side=(182,180,164); light=(240,238,226); shadow=(150,148,134)
        keyw=(240,238,228); keyg=(142,142,140); keyedge=(104,104,104)
        back_y, kb_y0, kb_y1, front_y, lip = 30, 48, 87, 90, 5
        bxl,bxr, fxl,fxr = 30,228, 18,240
        hump=None
    # ground shadow
    d.polygon(P([(fxl+4,front_y+lip),(fxr-4,front_y+lip),(fxr-8,front_y+lip+5),(fxl+8,front_y+lip+5)]),fill=(0,0,40))
    # top surface
    d.polygon(P([(bxl,back_y),(bxr,back_y),(fxr,front_y),(fxl,front_y)]),fill=body)
    # front face and right side face
    d.polygon(P([(fxl,front_y),(fxr,front_y),(fxr,front_y+lip),(fxl,front_y+lip)]),fill=side)
    d.line(P([(fxl,front_y),(fxr,front_y)]),fill=light,width=S)
    d.line(P([(bxl,back_y),(bxr,back_y)]),fill=light,width=S)
    # edge x at a given y (left/right) for the top surface
    def ex(y,left=True):
        t=(y-back_y)/(front_y-back_y)
        return (bxl+(fxl-bxl)*t) if left else (bxr+(fxr-bxr)*t)
    if hump:   # A500: raised rear section with a step and vent slots
        y0,y1=hump
        d.polygon(P([(ex(y0),y0),(ex(y0,0),y0),(ex(y1,0),y1),(ex(y1),y1)]),fill=light)
        d.polygon(P([(ex(y1),y1),(ex(y1,0),y1),(ex(y1+3,0),y1+3),(ex(y1+3),y1+3)]),fill=shadow)
        for i in range(26):
            x=ex(y0)+40+i*5.2
            if x>ex(y0,0)-8: break
            d.line(P([(x,y0+4),(x-1.5,y1-4)]),fill=shadow,width=S)
    else:      # A1200: flat rear deck with a vent strip and a line
        d.line(P([(ex(41),41),(ex(41,0),41)]),fill=shadow,width=S)
        for i in range(30):
            x=ex(33)+30+i*4.4
            if x>ex(33,0)-60: break
            d.line(P([(x,33),(x-0.6,38)]),fill=shadow,width=S)
    # keyboard: layout in key units, projected onto the sloped top
    U=1.0
    rows=[]
    fn=[("esc",0,1.25,1)]+[("f",1.75+i*1.5,1.4,1) for i in range(5)]+[("f",9.6+i*1.5,1.4,1) for i in range(5)]
    fn+=[("g",15.85,1.35,1),("g",17.35,1.35,1)]   # Del, Help
    r1=[("g",0,1,0)]+[("w",1+i,1,0) for i in range(13)]+[("g",14,1,0)]
    r2=[("g",0,1.5,0)]+[("w",1.5+i,1,0) for i in range(12)]+[("g",13.5,1.5,0)]
    r3=[("g",0,1,0),("g",1,1,0)]+[("w",2+i,1,0) for i in range(11)]+[("g",13,2,0)]
    r4=[("g",0,2.3,0)]+[("w",2.3+i,1,0) for i in range(10)]+[("g",12.3,2.7,0)]
    r5=[("g",0,1,0),("g",1,1.3,0),("w",2.3,9.4,0),("g",11.7,1.3,0),("g",13,1,0)]
    main=[r1,r2,r3,r4,r5]
    cur={3:[("g",16.75,1,0)],4:[("g",15.75,1,0),("g",16.75,1,0),("g",17.75,1,0)]}
    kp=[[("g",19.5+i,1,0) for i in range(4)]]+[[("w",19.5+i,1,0) for i in range(3)]+[("g",22.5,1,0)] for _ in range(3)]+[[("w",19.5,2,0),("w",21.5,1,0),("g",22.5,1,0)]]
    total=23.5
    nrows=6
    def proj(u,r):
        y=kb_y0+(kb_y1-kb_y0)*r/nrows
        l,rr=ex(y)+(9 if m=="a500" else 8),ex(y,0)-(9 if m=="a500" else 8)
        return (l+(rr-l)*u/total, y)
    def key(u,wid,r,col):
        g=0.12
        a=proj(u+g,r+g); b=proj(u+wid-g,r+g); c=proj(u+wid-g,r+1-g); e=proj(u+g,r+1-g)
        cc=proj(u+wid-g,r+1-g+0.18); ee=proj(u+g,r+1-g+0.18)
        d.polygon(P([e,c,cc,ee]),fill=keyedge)
        d.polygon(P([a,b,c,e]),fill=col)
        d.line(P([a,b]),fill=(255,255,255) if col!=keyg else (190,188,180),width=S)
    # well behind keys
    a=proj(-0.3,-0.3); b=proj(total+0.3,-0.3); c=proj(total+0.3,nrows+0.25); e=proj(-0.3,nrows+0.25)
    for t,u,w_,_ in fn: key(u,w_,0,keyg if t!="esc" else keyg)
    for i,row in enumerate(main):
        for t,u,w_,_ in row: key(u,w_,i+1,keyw if t=="w" else keyg)
    for i,row in cur.items():
        for t,u,w_,_ in row: key(u,w_,i+1,keyg)
    for i,row in enumerate(kp):
        for t,u,w_,_ in row: key(u,w_,i+1,keyw if t=="w" else keyg)
    # LEDs: power and drive, on the front-right of the top
    for i,col in enumerate([(0,220,0),(0,220,0)] if m=="a1200" else [(0,220,0),(0,220,0)]):
        if m=="a500":
            x=ex(front_y-1,0)-30+i*9; d.rectangle(P([(x,front_y-2.2),(x+5,front_y-0.8)]),fill=col)
        else:
            x=ex(44,0)-34+i*9; d.rectangle(P([(x,43.5),(x+5,45)]),fill=col)
    # floppy slot on the right side, seen on the side face
    sx=fxr; d.polygon(P([(bxr,back_y),(fxr,front_y),(fxr,front_y+lip),(bxr,back_y+lip*0.6)]),fill=side)
    fy=front_y-18 if m=="a500" else front_y-14
    t=(fy-back_y)/(front_y-back_y); x0=bxr+(fxr-bxr)*t
    d.line(P([(x0-1,fy+lip*0.5),(x0+3,fy+lip*0.5+5)]),fill=(30,30,30),width=2*S)
    return im.resize((W,H),Image.LANCZOS)

machine("a500").save(sys.argv[1]); machine("a1200").save(sys.argv[2])
