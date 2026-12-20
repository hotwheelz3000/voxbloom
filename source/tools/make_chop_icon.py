# ChopBloom icon: a glowing waveform cut into coloured slices. Usage: make_chop_icon.py <out dir>
import cairocffi as cairo, math, sys, os
out = sys.argv[1]
def icon(size, path):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size); c = cairo.Context(s); k = size/1024
    m, r = 100*k, 185*k; w = size-2*m
    c.new_sub_path()
    for (cx,cy,a0) in [(m+w-r,m+r,-90),(m+w-r,m+w-r,0),(m+r,m+w-r,90),(m+r,m+r,180)]:
        c.arc(cx,cy,r,math.radians(a0),math.radians(a0+90))
    c.close_path(); c.save(); c.clip()
    g = cairo.LinearGradient(0,m,0,m+w); g.add_color_stop_rgb(0,0x2a/255,0x12/255,0x5e/255); g.add_color_stop_rgb(1,0x08/255,0x0a/255,0x24/255)
    c.set_source(g); c.paint()
    for (col,x,y,rad) in [((1,.24,.65),280,300,520),((.24,.85,1),780,760,560),((1,.54,.24),820,200,330)]:
        rg = cairo.RadialGradient(x*k,y*k,0,x*k,y*k,rad*k); rg.add_color_stop_rgba(0,*col,.42); rg.add_color_stop_rgba(1,*col,0)
        c.set_source(rg); c.paint()
    cols=[(1,.54,.24),(1,.24,.65),(.24,.85,1),(.71,1,.24)]
    x0, x1, cy = 210*k, 814*k, 512*k
    slices = [210, 330, 470, 600, 700, 814]
    for i in range(len(slices)-1):
        a, b = slices[i]*k + 9*k, slices[i+1]*k - 9*k
        col = cols[i % 4]
        # glow
        for gl in range(3, 0, -1):
            c.set_source_rgba(*col, .10*(4-gl))
            c.rectangle(a-gl*6*k, cy-230*k-gl*6*k, (b-a)+gl*12*k, 460*k+gl*12*k); c.fill()
        c.set_source_rgba(*col, .22); c.rectangle(a, cy-230*k, b-a, 460*k); c.fill()
        # waveform bars inside the slice
        n = max(3, int((b-a)/(22*k)))
        for j in range(n):
            t = (slices[i] + (j+.5)*(slices[i+1]-slices[i])/n) / 1024
            h = (0.25 + 0.75*abs(math.sin(t*23.0 + i))) * math.exp(-((j+.5)/n)*1.6) * 200*k + 18*k
            bx = a + (j+.5)*(b-a)/n
            c.set_source_rgba(min(1,col[0]+.3),min(1,col[1]+.3),min(1,col[2]+.3),.95)
            c.rectangle(bx-5*k, cy-h, 10*k, 2*h); c.fill()
    c.restore()
    s.write_to_png(path)
for sz in (1024,512,256,128,64,32,16):
    icon(sz, os.path.join(out, f"ChopBloom_{sz}.png"))
