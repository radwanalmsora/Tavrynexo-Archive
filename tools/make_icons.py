#!/usr/bin/env python3
"""Generates every Tavrynexo Archive icon (PNG / ICO / toolbar BMP). Original artwork."""
from PIL import Image, ImageDraw
import struct, os, math, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from brand_icons import app_icon as brand_app_icon, archive_icon as brand_archive_icon
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets")
S = 8  # supersampling

def canvas(n): return Image.new("RGBA", (n*S, n*S), (0,0,0,0))
def rr(d, box, r, fill=None, outline=None, w=0):
    d.rounded_rectangle([v*S for v in box], r*S, fill=fill, outline=outline, width=int(w*S))
def ln(d, pts, fill, w): d.line([(x*S, y*S) for x, y in pts], fill=fill, width=max(1,int(w*S)), joint="curve")
def el(d, box, fill=None, outline=None, w=0): d.ellipse([v*S for v in box], fill=fill, outline=outline, width=int(w*S))
def pg(d, pts, fill, outline=None): d.polygon([(x*S, y*S) for x, y in pts], fill=fill, outline=outline)

TEAL=(0,150,168,255); DTEAL=(0,96,115,255); VIO=(112,72,214,255); DVIO=(70,40,150,255)
AMB=(255,183,40,255); RED=(226,60,70,255); GRN=(46,170,90,255); BLU=(48,120,220,255)
WHT=(255,255,255,255); GRY=(90,100,115,255); LGRY=(225,230,238,255)

# ---- drawing functions work in a 32-unit design space; scaled by caller ----
def app_icon(n=256):
    """Isometric crate (teal/violet) with a zipper seam, amber pull-tab and a 'T' mark."""
    im = Image.new("RGBA",(32*S,32*S),(0,0,0,0)); d = ImageDraw.Draw(im)
    pg(d,[(4,9),(16,15.5),(16,29.5),(4,22.5)],DTEAL)
    pg(d,[(28,9),(16,15.5),(16,29.5),(28,22.5)],VIO)
    pg(d,[(16,2.5),(28,9),(16,15.5),(4,9)],TEAL)
    ln(d,[(10,6.25),(22,12.75)],(255,255,255,235),0.5)
    for i in range(7):
        t=i/6; x=10+12*t; y=6.25+6.5*t
        pg(d,[(x,y-0.95),(x+0.95,y-0.45),(x,y+0.95),(x-0.95,y+0.45)],WHT if i%2 else (205,235,240,255))
    rr(d,(13.2,9.6,18.8,14.4),1.2,fill=AMB,outline=(160,100,0,255),w=0.35)
    pg(d,[(6.5,13.2),(13.3,16.9),(13.3,18.4),(11.3,17.3),(11.3,25),(9.6,24.1),(9.6,16.4),(6.5,14.7)],(255,255,255,240))
    ln(d,[(4,9),(16,2.5),(28,9)],(255,255,255,150),0.35)
    return im.resize((n,n),Image.LANCZOS)

def archive_icon(n=256):
    """Document-type icon for .zip/.tvx files: white page + teal band with zipper + amber slider."""
    im = Image.new("RGBA",(32*S,32*S),(0,0,0,0)); d = ImageDraw.Draw(im)
    page=[(7,2),(21,2),(27,8),(27,30),(7,30)]
    pg(d,page,WHT); ln(d,page+[page[0]],GRY,0.7)
    pg(d,[(21,2),(21,8),(27,8)],LGRY); ln(d,[(21,2),(21,8),(27,8)],GRY,0.6)
    d.rectangle([7*S,12*S,27*S,22*S],fill=TEAL)
    for i in range(5):
        y=12.6+i*1.9; d.rectangle([14.5*S,y*S,17*S,(y+1.0)*S],fill=WHT if i%2 else (190,235,240,255))
    rr(d,(13.5,19.5,18,24.5),1.0,fill=AMB,outline=(150,95,0,255),w=0.3)
    return im.resize((n,n),Image.LANCZOS)

def make_ico(path, drawer, sizes=(16,24,32,48,64,128,256)):
    """Writes a classic ICO (BMP/DIB frames, no PNG compression) so that old rc.exe accepts it."""
    frames = []
    for sz in sizes:
        im = drawer(sz)                                   # each frame rendered natively (crisp small sizes)
        px = im.tobytes("raw", "BGRA")
        rows = b"".join(px[(sz-1-y)*sz*4:(sz-y)*sz*4] for y in range(sz))          # bottom-up
        mask = b"\x00" * (((sz + 31)//32)*4*sz)                                       # AND mask: fully opaque (alpha rules)
        hdr = struct.pack("<IiiHHIIiiII", 40, sz, sz*2, 1, 32, 0, len(rows)+len(mask), 0, 0, 0, 0)
        frames.append((sz, hdr + rows + mask))
    out = struct.pack("<HHH", 0, 1, len(frames)); offset = 6 + 16*len(frames); data = b""
    for sz, blob in frames:
        out += struct.pack("<BBBBHHII", sz % 256, sz % 256, 0, 0, 1, 32, len(blob), offset + len(data)); data += blob
    open(path, "wb").write(out + data)

# ---------------- toolbar glyphs (48-unit space) ----------------
def g_add(d):
    rr(d,(6,14,42,40),4,fill=TEAL,outline=DTEAL,w=1.2); rr(d,(6,9,24,17),3,fill=DTEAL)
    el(d,(20,20,42,42),fill=GRN,outline=WHT,w=2); ln(d,[(31,25),(31,37)],WHT,3.2); ln(d,[(25,31),(37,31)],WHT,3.2)
def g_extract(d):
    rr(d,(6,16,42,40),4,fill=BLU,outline=(24,70,150,255),w=1.2); rr(d,(6,11,22,19),3,fill=(24,70,150,255))
    ln(d,[(24,5),(24,24)],AMB,4.5); pg(d,[(14,22),(34,22),(24,34)],AMB)
def g_test(d):
    pg(d,[(24,4),(41,10),(41,26),(24,44),(7,26),(7,10)],GRN); pg(d,[(24,9),(36,13),(36,25),(24,38),(12,25),(12,13)],(60,200,115,255))
    ln(d,[(16,23),(22,30),(33,16)],WHT,4)
def g_view(d):
    d.ellipse([4*S,12*S,44*S,36*S],fill=WHT,outline=GRY,width=int(1.5*S))
    el(d,(15,14,33,34),fill=VIO); el(d,(20,19,28,29),fill=(20,20,40,255)); el(d,(21.5,20,24.5,23),fill=WHT)
def g_delete(d):
    rr(d,(10,14,38,43),4,fill=GRY,outline=(50,58,70,255),w=1.2); rr(d,(7,9,41,15),2,fill=(70,80,95,255)); rr(d,(18,5,30,10),2,fill=(70,80,95,255))
    for x in (17,24,31): ln(d,[(x,20),(x,38)],(210,220,235,255),2.4)
def g_find(d):
    el(d,(6,6,32,32),fill=(200,235,255,200),outline=BLU,w=4); ln(d,[(28,28),(42,42)],DVIO,6); ln(d,[(13,14),(18,11)],WHT,2.4)
def g_wizard(d):
    ln(d,[(8,40),(30,18)],DVIO,6); ln(d,[(30,18),(34,14)],AMB,6)
    for cx,cy,r,c in ((34,8,5,AMB),(41,22,3,TEAL),(18,10,3,VIO),(9,24,2.4,GRN)):
        pg(d,[(cx,cy-r),(cx+r*.35,cy-r*.35),(cx+r,cy),(cx+r*.35,cy+r*.35),(cx,cy+r),(cx-r*.35,cy+r*.35),(cx-r,cy),(cx-r*.35,cy-r*.35)],c)
def g_info(d):
    el(d,(5,5,43,43),fill=BLU,outline=(24,70,150,255),w=1.5); el(d,(21,10,27,16),fill=WHT); rr(d,(21,20,27,36),2,fill=WHT)
def g_comment(d):
    rr(d,(5,7,43,33),7,fill=TEAL,outline=DTEAL,w=1.2); pg(d,[(13,31),(13,43),(25,32)],TEAL)
    for y in (15,21,27): ln(d,[(12,y),(36 if y!=27 else 28,y)],WHT,2.6)
def g_sfx(d):
    rr(d,(6,10,42,40),5,fill=VIO,outline=DVIO,w=1.2); pg(d,[(27,12),(15,26),(23,26),(20,38),(33,22),(25,22)],AMB)
def g_repair(d):
    ln(d,[(10,40),(30,20)],GRY,8); el(d,(24,3,44,23),fill=GRY); el(d,(31,6,45,18),fill=(0,0,0,0)); pg(d,[(30,10),(46,2),(46,16)],(0,0,0,0))
    ln(d,[(8,42),(13,37)],RED,6)
def g_virus(d):
    el(d,(12,12,36,36),fill=GRN,outline=(20,110,60,255),w=1.5)
    for a in range(0,360,45):
        c,s=math.cos(math.radians(a)),math.sin(math.radians(a)); x,y=24+17*c,24+17*s
        ln(d,[(24+10*c,24+10*s),(x,y)],(20,110,60,255),2.6); el(d,(x-2.2,y-2.2,x+2.2,y+2.2),fill=(20,110,60,255))
    el(d,(18,19,22,23),fill=WHT); el(d,(26,19,30,23),fill=WHT)

GLYPHS = [g_add,g_extract,g_test,g_view,g_delete,g_find,g_wizard,g_info,g_virus,g_comment,g_sfx,g_repair]
NAMES  = ["add","extract","test","view","delete","find","wizard","info","virusscan","comment","sfx","repair"]

def glyph(fn, n):
    im = Image.new("RGBA",(48*S,48*S),(0,0,0,0)); fn(ImageDraw.Draw(im)); return im.resize((n,n),Image.LANCZOS)

def save_bmp32(img, path):
    w,h = img.size; px = img.tobytes("raw","BGRA")
    rows = b"".join(px[(h-1-y)*w*4:(h-y)*w*4] for y in range(h))
    hdr = struct.pack("<2sIHHI",b"BM",14+40+len(rows),0,0,54)
    info = struct.pack("<IiiHHIIiiII",40,w,h,1,32,0,len(rows),2835,2835,0,0)
    open(path,"wb").write(hdr+info+rows)

def main():
    os.makedirs(f"{OUT}/toolbar", exist_ok=True)
    brand_app_icon(1024).save(f"{OUT}/app_icon.png"); brand_archive_icon(1024).save(f"{OUT}/archive_icon.png")
    make_ico(f"{OUT}/app.ico", brand_app_icon); make_ico(f"{OUT}/archive.ico", brand_archive_icon)
    for fn,name in zip(GLYPHS,NAMES): glyph(fn,128).save(f"{OUT}/toolbar/{name}.png")
    for size in (48,32):
        strip = Image.new("RGBA",(size*len(GLYPHS),size),(0,0,0,0))
        for i,fn in enumerate(GLYPHS): strip.paste(glyph(fn,size),(i*size,0))
        save_bmp32(strip, f"{OUT}/toolbar{size}.bmp")
    print("icons ok")
main()
