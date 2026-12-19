import cairocffi as cairo, math, sys, os
out = sys.argv[1]
def icon(size, path):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size); c = cairo.Context(s); k = size/1024
    # macOS squircle-ish rounded rect with margin
    m, r = 100*k, 185*k; w = size-2*m
    c.new_sub_path()
    for (cx,cy,a0) in [(m+w-r,m+r,-90),(m+w-r,m+w-r,0),(m+r,m+w-r,90),(m+r,m+r,180)]:
        c.arc(cx,cy,r,math.radians(a0),math.radians(a0+90))
    c.close_path(); c.save(); c.clip()
    g = cairo.LinearGradient(0,m,0,m+w); g.add_color_stop_rgb(0,0x2a/255,0x12/255,0x5e/255); g.add_color_stop_rgb(1,0x08/255,0x0a/255,0x24/255)
    c.set_source(g); c.paint()
    for (col,x,y,rad) in [((1,.24,.65),300,250,520),((.24,.85,1),760,820,560),((1,.54,.24),860,180,330)]:
        rg = cairo.RadialGradient(x*k,y*k,0,x*k,y*k,rad*k); rg.add_color_stop_rgba(0,*col,.45); rg.add_color_stop_rgba(1,*col,0)
        c.set_source(rg); c.paint()
    cols=[(1,.24,.65),(1,.54,.24),(.71,1,.24),(.24,.85,1),(.61,.48,1),(1,.36,.8)]
    cx=cy=512*k
    for i in range(6):
        c.save(); c.translate(cx,cy); c.rotate(i*math.pi/3)
        c.save(); c.scale(95*k,175*k); c.arc(0,-1.05,1,0,2*math.pi); c.restore()
        lg = cairo.LinearGradient(0,-380*k,0,0); r_,g_,b_=cols[i]
        lg.add_color_stop_rgba(0,min(1,r_+.25),min(1,g_+.25),min(1,b_+.25),.95); lg.add_color_stop_rgba(1,r_*.7,g_*.7,b_*.7,.85)
        c.set_source(lg); c.fill(); c.restore()
    # centre: disc with a 2x2 drum-pad grid
    c.arc(cx,cy,138*k,0,2*math.pi); c.set_source_rgb(.97,.95,1); c.fill()
    pad, gap, rr = 74*k, 16*k, 15*k
    for (ix,iy,col) in [(-1,-1,(.11,.06,.25)),(0,-1,(1,.24,.65)),(-1,0,(.24,.85,1)),(0,0,(.11,.06,.25))]:
        x = cx + ix*(pad+gap/2) + (gap/2 if ix==0 else 0); y = cy + iy*(pad+gap/2) + (gap/2 if iy==0 else 0)
        c.new_sub_path()
        for (ax,ay,a0) in [(x+pad-rr,y+rr,-90),(x+pad-rr,y+pad-rr,0),(x+rr,y+pad-rr,90),(x+rr,y+rr,180)]:
            c.arc(ax,ay,rr,math.radians(a0),math.radians(a0+90))
        c.close_path(); c.set_source_rgb(*col); c.fill()
    c.restore()
    s.write_to_png(path)
for sz in (1024,512,256,128,64,32,16):
    icon(sz, os.path.join(out, f"BeatBloom_{sz}.png"))
