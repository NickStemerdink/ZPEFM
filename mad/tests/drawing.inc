// Include between plugin.cpp and mad.cpp. Only unqualified drawing calls in
// zpefm::mad use these doubles. Shared HUD and wheel checks stay in the host.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <locale>
#include <string>
#include <vector>

namespace drawing {
enum Kind { Line, Poly, Rect, Text };
struct Call {
    Kind kind;
    float x,y,x2,y2; // Normalized endpoints, box corners or text origin.
    float width; // Line thickness, rectangle width or text height in SDK units.
    unsigned rgba;
    std::string text{};
    int align=0;
    std::vector<float> points{};
    float diameter(unsigned i) const {
        assert(kind==Poly && i<points.size()/4);
        const auto j=points.size()-2-2*i;
        return std::hypot((points[2*i]-points[j])*16.f/9.f,points[2*i+1]-points[j+1]);
    }
};
inline std::vector<Call> calls;
inline void reset() { calls.clear(); }
inline bool has(unsigned rgb) {
    return std::any_of(calls.begin(),calls.end(),[&](const Call& c){ return c.rgba>>8==rgb; });
}
inline bool onlyGeometry() {
    return !calls.empty() &&
           std::all_of(calls.begin(),calls.end(),[](const Call& c){ return c.kind==Line || c.kind==Poly; });
}
inline bool cable() {
    return std::any_of(calls.begin(),calls.end(),[](const Call& c) {
        return c.kind==Poly;
    });
}
inline void record(const Call& c) {
    if (!(c.rgba & 255)) return;
    // The host clips the polygon's expanded edges at the viewport.
    const float tolerance=c.kind==Poly ? .06f : .000001f;
    for (float v : {c.x,c.y,c.x2,c.y2}) assert(v>=-tolerance && v<=1.f+tolerance);
    assert(std::isfinite(c.width) && c.width>=0);
    calls.push_back(c);
}

// Optional headless preview. Wine draws flat ends and clamps thickness to
// one pixel. Text uses an approximate system font in place of GDI.
inline void save() {
    const char* path=std::getenv("MAD_PREVIEW");
    if (!path || !*path) return;
    const std::string file=path;
    assert(file.size()>4 && file.substr(file.size()-4)==".svg");
    std::ofstream out(file);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(4) << std::setfill('0');
    constexpr float w=1920, h=1080;
    out << R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="1920" height="1080" viewBox="0 0 1920 1080">
<defs><linearGradient id="neutral" x2="0" y2="1">
<stop stop-color="#a7b3bd"/><stop offset="1" stop-color="#31363e"/>
</linearGradient></defs>
<rect width="1920" height="1080" fill="url(#neutral)"/>
)svg";
    for (const Call& c : calls) {
        const auto x=c.x*w, y=c.y*h;
        if (c.kind==Line)
            out << "<line x1=\"" << x << "\" y1=\"" << y << "\" x2=\"" << c.x2*w
                << "\" y2=\"" << c.y2*h << "\" stroke-width=\"" << std::max(1.f,c.width*h)
                << "\" stroke=\"#";
        else if (c.kind==Poly) {
            out << "<polygon points=\"";
            for (size_t i=0;i<c.points.size();i+=2)
                out << c.points[i]*w << ',' << c.points[i+1]*h << ' ';
            out << "\" fill-rule=\"evenodd\" fill=\"#";
        } else if (c.kind==Rect)
            out << "<rect x=\"" << x << "\" y=\"" << y << "\" width=\"" << c.width*w
                << "\" height=\"" << (c.y2-c.y)*h << "\" fill=\"#";
        else {
            constexpr const char* anchor[]={"start","middle","end"};
            out << "<text x=\"" << x << "\" y=\"" << y+c.width*h*.85f
                << "\" font-family=\"sans-serif\" font-size=\"" << c.width*h
                << "\" text-anchor=\"" << anchor[c.align] << "\" fill=\"#";
        }
        out << std::hex << std::setw(6) << (c.rgba>>8) << std::dec
            << "\" opacity=\"" << (c.rgba&255)/255.f << '"';
        if (c.kind==Text) {
            out << '>';
            for (char ch : c.text) {
                if (ch=='&') out << "&amp;";
                else if (ch=='<') out << "&lt;";
                else if (ch=='>') out << "&gt;";
                else out << ch;
            }
            out << "</text>\n";
        } else out << "/>\n";
    }
    out << "</svg>\n";
    out.close();
}
}

namespace zpefm::mad {
inline void drawPoly(const float* xy,int n,unsigned rgba) {
    assert(!sim::world.wheel && n>=4 && n<=64 && n%2==0);
    drawing::Call c{drawing::Poly,xy[0],xy[1],xy[0],xy[1],0,rgba};
    c.points.assign(xy,xy+2*n);
    for (int i=0;i<2*n;i+=2) {
        assert(std::isfinite(xy[i]) && std::isfinite(xy[i+1]));
        c.x=std::min(c.x,xy[i]);
        c.y=std::min(c.y,xy[i+1]);
        c.x2=std::max(c.x2,xy[i]);
        c.y2=std::max(c.y2,xy[i+1]);
    }
    drawing::record(c);
    if (sim::world.cablesEnabled) ++sim::world.cablesDrawn;
}
inline void drawLine(float x,float y,float x2,float y2,float width,unsigned rgba) {
    auto& world=sim::world;
    if (world.wheel) return ::drawLine(x,y,x2,y2,width,rgba);
    if (!(rgba & 255)) return;
    drawing::record({drawing::Line,x,y,x2,y2,width,rgba});
    if (!world.cablesEnabled || rgba==0x101010B0) world.reticle=true;
    if (rgba==0x62F1F4FF) world.cyan=true;
    if (rgba==0xFFC162FF) world.amber=true;
}
inline void drawRect(float x,float y,float width,float height,unsigned rgba) {
    if (sim::world.wheel) return ::drawRect(x,y,width,height,rgba);
    assert(height>=0);
    drawing::record({drawing::Rect,x,y,x+width,y+height,width,rgba});
}
inline void drawText(const char* label,float x,float y,float size,unsigned rgba,int align) {
    if (sim::world.wheel) return ::drawText(label,x,y,size,rgba,align);
    assert(label && align>=0 && align<=2);
    drawing::record({drawing::Text,x,y,x,y,size,rgba,label,align});
}
}
