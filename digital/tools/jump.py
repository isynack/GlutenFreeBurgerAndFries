import math
G=3  # gravity, fp/tick^2 (physics.h)
BOOST = 1.6   # the ramp throws the ball: upward speed x this (BOOST_NUM / BOOST_DEN in demo_course.c)
SLOPE = 8.0   # the hill drops 1 px per this many px (SLOPE_SHIFT)

def flight(s, H, L, drop_px, ramp_len_px=32, R=3.0, s_jit=0):
    """objects frame, heights up-positive in fp (64/px). ball leaves ramp end moving s fp/tick forward.
    returns list of (dz_px_since_launch, ball_bottom_height_px_above_A_top)"""
    m = H/ L
    vrel = round(H*64/ L * s/64 * BOOST)  # fp/tick: surface rise = H/L * s  (s in fp/tick) -> fp/tick
    h = (H + R*math.sqrt(1+m*m))*64
    out=[]; dz=0.0
    for t in range(1,400):
        vrel -= G; h += vrel; dz += s/64
        out.append((dz, h/64-R, t))
        if h/64-R < -40: break
    return out
def feasible(s, H, L, Lflat, U=2.7, margin=2.0, Lp=80):
    res=[]
    for G in range(4,250,2):
        D=(Lp/2+G+Lp/2)/SLOPE           # B top below A top, px
        tr=flight(s,H,L,D)
        # edge arrival: ball centre z reaches z_Bf-3  -> dz = G-3 (+ one tick of jitter, s/64)
        dz_edge=G-3+s/64
        hb=None
        for dz,hh,t in tr:
            if dz>=dz_edge: hb=hh;break
        if hb is None: continue
        clear = hb-(-D+2*U) >= margin
        # landing (late case): B top lower by 2U ->  first tick ball bottom <= -D-2U
        land=None
        for dz,hh,t in tr:
            if hh <= -D-2*U and dz>G: land=dz;break
        if land is None: continue
        ok = clear and (land-G) <= Lflat-6 and (land-G)>=0
        res.append((G,ok,round(hb+D-2*U,1),round(land-G,1)))
    return res
for H,L in ((10,32),(12,32),(8,32),(6,32)):
  print("ramp H=%d L=%d (slope %.2f)"%(H,L,H/L))
  for sp in (64,96,128,160,192):
    f=feasible(sp,H,L,Lflat=48)
    oks=[g for g,ok,_,_ in f if ok]
    print("  s=%.2f px/tick  feasible gaps: %s"%(sp/64, (min(oks),max(oks)) if oks else None))
print("\n--- window per (speed, H), ramp length 32, flat 48")
for sp in (64,72,96,128,160,192):
    row=[]
    for H in (0,1,2,3,4,5,6,8,10,12,14,16,18):
        f=feasible(sp,H,32,Lflat=48)
        oks=[g for g,ok,_,_ in f if ok]
        row.append("H%2d:%s"%(H,("%d-%d"%(min(oks),max(oks))) if oks else "--"))
    print("s=%.2f "%(sp/64)+"  ".join(row))
