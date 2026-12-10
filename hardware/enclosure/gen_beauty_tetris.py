#!/usr/bin/env python3
"""Beauty render of the board mid-Tetris-game (translucent caps, LEDs through)."""
import os, numpy as np, trimesh, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
from PIL import Image, ImageFilter

HERE=os.path.dirname(__file__); PROJ=os.path.join(HERE,"..","project"); OUT=os.path.join(HERE,"..")
PITCH=19.05; C0=14.8; N=9
CAP_GRID=["RBBBBBBBB","WWBWBWBWB","WBWBWBWBW","WWBWBWBWB","WBWBWBWBW",
          "WWBWBWBWB","WBWBWBWBW","WWBWBWBWB","WBWBWBWBW"]
CAPRGB={'R':(225,25,25),'W':(238,238,244),'B':(16,16,20)}
TRANSPARENCY=0.65

# Tetris field (8x8, row0=top). C=I3 cyan, O=square yellow, L=L3 orange, F=falling
FIELD=["........",
       "...FF...",
       "...F....",
       "........",
       "........",
       ".....C..",
       ".OO..C..",
       "COOLLCC."]
TCOL={'C':(0,255,255),'O':(255,255,0),'L':(255,140,0),'F':(255,140,0),'.':(0,0,0)}

LIGHT=np.array([0.35,-0.5,0.9]); LIGHT/=np.linalg.norm(LIGHT)
def shade(mesh,rgb,emis):
    d=np.clip(mesh.face_normals@LIGHT,0,1)
    s=(0.72+0.28*d) if emis else (0.33+0.67*d)
    return np.clip(s[:,None]*(np.array(rgb)/255.0)[None,:],0,1)
def facecolors(mesh,rgb,alpha,emis=False):
    return np.column_stack([shade(mesh,rgb,emis),np.full(len(mesh.faces),alpha)])

base=trimesh.load(os.path.join(PROJ,"base_enclosure.stl"))
top =trimesh.load(os.path.join(PROJ,"top_plate.stl"))
cx=(base.bounds[0][0]+base.bounds[1][0])/2; cy=(base.bounds[0][1]+base.bounds[1][1])/2
PCB_OFF=cx-91
topA=top.copy(); topA.apply_translation([0,0,16.6]); PLATE_TOP=16.6+7.5

def cap_mesh(xc,yc):
    lo=trimesh.creation.box(extents=[18,18,3.5]); lo.apply_translation([xc,yc,PLATE_TOP+1.75])
    hi=trimesh.creation.box(extents=[16,16,4.5]); hi.apply_translation([xc,yc,PLATE_TOP+3.5+2.25])
    return lo,hi

def led_color(r,c):
    if 1<=r<=8 and 1<=c<=8:
        return TCOL[FIELD[r-1][c-1]]
    # outer-ring Tetris control hints (dim)
    if (r,c)==(0,1): return (60,60,80)    # left
    if (r,c)==(0,2): return (80,55,0)     # rotate
    if (r,c)==(0,3): return (60,60,80)    # right
    if (r,c)==(0,5): return (0,60,60)     # soft
    if (r,c)==(0,6): return (0,80,0)      # hard
    if (r,c)==(8,0): return (0,60,60)     # WCLK soft
    if (r,c)==(0,8): return (80,55,0)     # BCLK rotate
    if (r,c)==(0,0): return (90,20,20)    # M
    if c==0 and 1<=r<=3: return (50,0,60)  # level bar
    return (0,0,0)

def cell_color(r,c):
    cap=np.array(CAPRGB[CAP_GRID[r][c]],float); led=np.array(led_color(r,c),float)
    vis=(1-TRANSPARENCY)*cap+TRANSPARENCY*led
    return tuple(vis), led.max()>0

def render(out, elev, azim):
    fig=plt.figure(figsize=(12,10),dpi=170); fig.patch.set_facecolor("#05070c")
    ax=fig.add_subplot(111,projection="3d"); ax.set_facecolor("#05070c")
    tri=[]; col=[]
    def push(m,rgb,a,e=False): tri.append(m.vertices[m.faces]); col.append(facecolors(m,rgb,a,e))
    CASE=(28,30,38); push(base,CASE,1.0); push(topA,CASE,1.0)
    for r in range(N):
        for c in range(N):
            xc=C0+c*PITCH+PCB_OFF; yc=C0+r*PITCH+PCB_OFF
            rgb,e=cell_color(r,c); lo,hi=cap_mesh(xc,yc)
            push(lo,rgb,0.96 if e else 0.9,e); push(hi,rgb,0.96 if e else 0.9,e)
    pcm=Poly3DCollection(np.vstack(tri),facecolors=np.vstack(col),edgecolors="none",linewidths=0)
    pcm.set_zsort("average"); ax.add_collection3d(pcm)
    span=(base.bounds[1][:2]-base.bounds[0][:2]).max()/2*1.01; zmax=PLATE_TOP+9
    ax.set_xlim(cx-span,cx+span); ax.set_ylim(cy-span,cy+span); ax.set_zlim(0,zmax)
    ax.set_box_aspect((2*span,2*span,zmax)); ax.view_init(elev=elev,azim=azim); ax.set_axis_off()
    tmp=out+".tmp.png"; plt.savefig(tmp,facecolor="#05070c",bbox_inches="tight",pad_inches=0.15); plt.close(fig)
    img=Image.open(tmp).convert("RGB"); arr=np.asarray(img).astype(np.float32)
    mask=np.clip((arr.max(2)-120)/135,0,1)[...,None]
    bright=Image.fromarray((arr*mask).astype(np.uint8)); acc=np.zeros_like(arr)
    for rad,inten in [(5,0.6),(12,0.5),(26,0.4),(48,0.3)]:
        acc+=np.asarray(bright.filter(ImageFilter.GaussianBlur(rad))).astype(np.float32)*inten
    o=255-(255-arr)*(255-np.clip(acc,0,255))/255
    Image.fromarray(np.clip(o,0,255).astype(np.uint8)).save(out); os.remove(tmp); print("wrote",os.path.basename(out))

render(os.path.join(OUT,"beauty_tetris_hero.png"), 28, -52)
render(os.path.join(OUT,"beauty_tetris_top.png"), 72, -90)
