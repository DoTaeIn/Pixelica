"""Reproducible original pixel-art covers for the sample/test catalogs (stdlib)."""
import argparse
from pathlib import Path
import math
import struct

def cover(kind):
    n=128
    colors=[(25,32,75),(72,123,112),(184,145,100),(78,53,118),(150,106,133),(41,99,129),(84,111,144)]
    sky=colors[kind%7]
    out=[sky]*(n*n)
    def rect(x,y,w,h,c):
        for py in range(max(0,y),min(n,y+h)):
            for px in range(max(0,x),min(n,x+w)):out[py*n+px]=c
    def circle(x,y,r,c):
        for yy in range(-r,r+1):
            half=int(math.sqrt(r*r-yy*yy));rect(x-half,y+yy,2*half+1,1,c)
    if kind%7 in (0,3,6):
        for i in range(35):rect((i*37+11)%n,(i*19+6)%88,1+(i%7==0),1,(220,228,240))
        circle(96,26,13,(255,237,183))
        if kind%7==3:circle(102,20,12,sky)
        for x in range(n):
            y=int(78+12*math.sin(x*.05)+7*math.cos(x*.11));rect(x,y,1,n-y,(34,65,67))
        rect(0,105,n,23,(39,83,87));rect(60,90,8,12,(210,158,143));rect(61,83,6,8,(250,211,170))
    elif kind%7==1:
        circle(102,24,13,(240,216,157));rect(0,95,n,33,(72,101,71))
        for x,y in [(18,66),(40,56),(101,70),(73,43)]:
            rect(x-2,y,5,37,(104,78,57))
            for j in range(30):rect(x-j//2,y-30+j,j+1,1,(39,79,66))
        rect(56,93,10,16,(229,183,130));rect(58,87,6,7,(244,216,177))
    elif kind%7==2:
        rect(0,0,n,64,(190,163,126));circle(98,27,12,(250,224,161));rect(0,64,n,64,(119,120,100))
        for y in range(65,128):
            half=(y-45)//2;rect(64-half,y,half*2,1,(70,79,88))
        for y in range(67,128,14):rect(63,y,3,8,(230,214,159))
        rect(48,89,34,23,(225,173,123));rect(53,82,24,14,(214,183,139));rect(56,85,18,8,(76,112,130));rect(50,108,7,6,(42,49,58));rect(74,108,7,6,(42,49,58))
    elif kind%7==4:
        for j,(x,y,c) in enumerate([(20,23,(234,197,134)),(66,23,(132,181,160)),(20,70,(149,173,205)),(66,70,(195,157,187))]):
            rect(x,y,36,36,c);circle(x+18,y,7,c);circle(x+36,y+18,7,c)
    else:
        circle(100,24,12,(242,217,164));rect(0,62,n,66,(38,94,118))
        for y in range(66,128,12):
            for x in range((y*3)%17,n,32):rect(x,y,20,2,(100,163,174))
        rect(35,88,64,10,(168,118,79));rect(39,99,56,4,(103,76,63));rect(62,46,3,42,(231,207,156))
        for y in range(49,83):rect(66,y,(y-46)//2,1,(242,226,189))
    return out

def write_bmp(path,kind):
    rgb=cover(kind);n=128
    payload=b''.join(bytes((b,g,r)) for row in range(n-1,-1,-1) for r,g,b in rgb[row*n:(row+1)*n])
    header=b'BM'+struct.pack('<IHHI',54+len(payload),0,0,54)+struct.pack('<IiiHHIIiiII',40,n,n,1,24,0,len(payload),2835,2835,0,0)
    path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(header+payload)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--kind',type=int,default=0)
    args=p.parse_args();write_bmp(args.output,args.kind)
