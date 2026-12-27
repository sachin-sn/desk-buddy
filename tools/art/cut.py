"""Cuts the 36 animal poses out of the reference sheets (ref/*.png): used by make_art.py."""
import os
import cv2, numpy as np
from PIL import Image, ImageDraw
REF=os.path.join(os.path.dirname(os.path.abspath(__file__)),'ref')
XS=[142,390,636,880]; YS={'cat':[283,567,848],'dog':[281,564,846],'monkey':[277,562,846]}

# Per pose, in tile pixels (200x200 round the dial centre): boxes to clear. ('r',x0,y0,x1,y1) clears everything in
# the box; ('k',...) keeps the animal's own colour (for items tucked behind the animal).
E={
'cat':{1:[('r',118,30,165,78),('r',138,60,158,100),('r',50,163,72,182)],
 2:[('r',80,30,120,76),('r',100,60,170,88),('r',130,60,170,104)],
 3:[('r',80,28,118,70),('p',[(141,86),(180,86),(180,132),(139,128),(139,98)]),('r',90,64,112,72)],
 4:[('r',80,30,120,73)],
 5:[('k',78,26,122,62),('r',120,125,175,168)],
 6:[('r',80,30,122,73),('r',135,158,152,178)],
 7:[('k',80,26,122,66),('p',[(42,124),(72,122),(80,136),(76,154),(88,162),(108,164),(108,174),(70,172),(44,160)])],
 8:[('k',78,28,122,74),('p',[(30,122),(68,122),(72,136),(68,150),(74,153),(98,160),(98,168),(70,166),(30,166)])],
 9:[('r',82,28,122,71),('c',46,100,20),('p',[(28,112),(52,114),(62,140),(82,153),(82,164),(56,158),(38,140)])],
 10:[('k',78,26,122,76),('c',49,78,19),('r',40,94,60,122),('r',132,160,152,180)],
 11:[('k',74,26,122,74),('c',61,58,20),('r',36,76,58,100)],
 12:[('k',80,30,120,71),('k',128,66,175,114),('r',134,160,156,180),('r',92,66,108,73)]},
'dog':{1:[('r',80,15,112,75),('r',105,28,145,82)],
 2:[('r',80,15,135,44),('r',120,48,172,80),('r',122,74,140,82)],
 3:[('r',80,15,135,48)], 4:[('r',80,15,135,48),('r',18,122,37,154)],
 5:[('r',80,15,135,52),('p',[(148,80),(172,88),(158,136),(132,130),(136,116),(144,104)])],
 6:[('r',80,15,135,50)], 7:[('r',80,15,135,48)],
 8:[('r',80,15,135,48),('r',34,110,78,142)],
 9:[('r',80,18,135,52),('r',15,88,62,116)],
 10:[('r',80,18,135,52),('p',[(28,56),(48,54),(76,86),(68,100),(28,78)]),('r',134,164,152,182),('r',64,74,78,87)],
 11:[('r',80,18,135,52),('p',[(46,34),(68,32),(94,76),(76,86)])],
 12:[('r',80,22,135,72),('r',136,135,172,170)]},
'monkey':{}}
# the monkey's bananas are yellow, unlike the monkey: boxes in which yellow (and its outline) is cleared
Y={1:[(70,15,130,62)],2:[(75,25,115,70),(95,55,160,105)],3:[(90,15,120,75),(108,80,170,115)],4:[(85,20,125,75)],
 5:[(70,15,130,55)],6:[(80,20,115,70),(80,140,115,180)],7:[(80,15,120,48)],8:[(80,15,120,48)],
 9:[(75,20,120,70),(25,85,80,118)],10:[(75,20,120,80)],11:[(55,20,125,75)],12:[(80,20,125,66)]}

# The dog and monkey sheets carry the image generator's see-through sparkle over pose 12. Its shape and
# strength were fitted to the picture, so the colours underneath can be worked back out.
SPARKLE=(904,904,27.0,0.24,0.65)
_sheets={}
def sheet(n):
    if n not in _sheets:
        a=np.array(Image.open(os.path.join(REF,'%s.png'%n)).convert('RGB')).astype(float)
        if n in ('dog','monkey'):
            cx,cy,r,al,p=SPARKLE
            yy,xx=np.mgrid[0:a.shape[0],0:a.shape[1]].astype(float)
            m=sum(((np.abs(xx+ox-cx)/r)**p+(np.abs(yy+oy-cy)/r)**p<=1).astype(float) for ox in (.25,.75) for oy in (.25,.75))/4
            k=(m*al)[...,None]; a=np.clip((a-255*k)/(1-k),0,255)
        _sheets[n]=Image.fromarray(a.astype(np.uint8),'RGB')
    return _sheets[n]
def tile(n,i):
    im=sheet(n); x=XS[(i-1)%4]; y=YS[n][(i-1)//4]
    return np.array(im.crop((x-100,y-100,x+100,y+100)))

def clean(n,i):
    t=tile(n,i)
    bg=np.median(t[(np.abs(t.astype(int)-[252,246,230]).sum(2)<40)],axis=0)
    hsv=cv2.cvtColor(t,cv2.COLOR_RGB2HSV)
    h,s,v=[hsv[...,k].astype(int) for k in range(3)]
    fg=(np.abs(t.astype(float)-bg).sum(2)>22).astype(np.uint8)
    def region(op):
        m=np.zeros(fg.shape,np.uint8)
        if op[0] in 'rk': m[op[2]:op[4],op[1]:op[3]]=1
        elif op[0]=='c': cv2.circle(m,(op[1],op[2]),op[3],1,-1)
        else: cv2.fillPoly(m,[np.array(op[1])],1)
        return m>0
    for op in E[n].get(i,[]):
        box=region(op)
        if op[0]=='k': box&=~((h>=5)&(h<=25)&(s>75))        # keep orange fur and its brown outline
        fg[box]=0
    if n=='monkey':
        for x0,y0,x1,y1 in Y[i]:
            box=np.zeros(fg.shape,np.uint8); box[y0:y1,x0:x1]=1
            yel=((h>=18)&(h<=34)&(s>95)&(v>170)&(box>0)).astype(np.uint8)
            grow=cv2.dilate(yel,np.ones((5,5),np.uint8))
            fur=((h<17)&(s>120)&(v>80)&(v<215))          # the monkey's brown
            fg[(grow>0)&(box>0)&~fur]=0
    if n=='monkey' and i==12: fg[158:178,38:56]=0
    yy,xx=np.mgrid[0:200,0:200]; fg[(xx-100)**2+(yy-100)**2>84**2]=0
    # keep the animal: big pieces near the middle, and whatever touches them (numbers, leaves, sparkles go)
    num,lab,st,cen=cv2.connectedComponentsWithStats(fg,connectivity=8)
    big=[k for k in range(1,num) if st[k,4]>500 and np.hypot(*(cen[k]-100))<62]
    main=np.isin(lab,big).astype(np.uint8)
    near=cv2.dilate(main,np.ones((7,7),np.uint8))
    keep=main.copy()
    for k in range(1,num):
        c=np.hypot(*(cen[k]-100))
        if k not in big and c<60 and st[k,4]>12 and (near[lab==k]).any(): keep[lab==k]=1
    # fill holes (pale bellies are close to the background colour)
    cs,_=cv2.findContours(keep,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_NONE)
    solid=np.zeros_like(keep); cv2.drawContours(solid,cs,-1,1,-1)
    solid=cv2.dilate(solid,np.ones((3,3),np.uint8))
    for op in E[n].get(i,[]):
        if op[0]!='k': solid[region(op)]&=keep[region(op)]
    rgba=np.dstack([t,solid*255])
    return rgba,bg

