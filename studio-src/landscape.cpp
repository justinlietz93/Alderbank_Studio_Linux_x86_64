#include "scene_aperture.hpp"
#include "tree_scale.hpp"
#include "world_scale.hpp"
#include "landscape.hpp"
#include "study.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace {
using Color = std::uint32_t;
constexpr double tau=6.283185307179586;
using P=MapPoint;
struct V {double x,y,z=0;};
using Poly=std::vector<P>;
Color tint(Color a,Color b,double t){
    t=std::clamp(t,0.,1.);
    auto channel=[&](int k){return std::uint32_t(std::lround(((a>>k)&255)*(1-t)+((b>>k)&255)*t));};
    return (channel(16)<<16)|(channel(8)<<8)|channel(0);
}
double noise(unsigned seed,int x,int y,int k){
    std::uint32_t n=seed ^ (std::uint32_t(x+11)*1597334677u) ^ (std::uint32_t(y+31)*3812015801u) ^ (std::uint32_t(k+1)*122949829u);
    n=(n^(n>>16))*0x045d9f3bu;
    return double(n^(n>>16))/4294967296.;
}
double lerp(double a,double b,double v){return a+(b-a)*v;}
double field(unsigned seed,double x,double y,int k){
    int i=int(std::floor(x)),j=int(std::floor(y));
    double u=x-i,v=y-j;
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    return lerp(lerp(noise(seed,i,j,k),noise(seed,i+1,j,k),u),
                lerp(noise(seed,i,j+1,k),noise(seed,i+1,j+1,k),u),v);
}
class Brush {
public:
    Frame& image;
    ObjectPicks* picks;
    std::uint16_t owner=0;
    scene::Cutaway cut;
    bool canopy=false;
    bool leafInsideOpening(P centre,double rx,double ry)const{
        return cut.leaves && cut.leaves->containsCluster(centre.x,centre.y,rx,ry);
    }
    explicit Brush(Frame& f,ObjectPicks* surface):image(f),picks(surface){}
    void mark(int y,int from,int to){
        if(picks && owner && from<to)
            std::fill_n(picks->owners.data()+size_t(y)*image.width+from,to-from,owner);
    }
    // Scan convert through pixel centres, using a half-open edge convention.
    // All hand-cut silhouettes fit in the fixed twelve-crossing buffer.
    void fill(const Poly& pts,Color c) {
        if(pts.size()<3)return;
        double top=pts[0].y,bottom=top;
        for(auto p:pts){top=std::min(top,p.y);bottom=std::max(bottom,p.y);}
        int first=std::max(0,int(std::ceil(top-.5))),last=std::min(image.height,int(std::ceil(bottom-.5)));
        for(int y=first;y<last;y++){
            std::array<double,16> xs{};
            int n=0;
            const double scan=y+.5;
            for(std::size_t i=0,j=pts.size()-1;i<pts.size();j=i++){
                auto a=pts[j],b=pts[i];
                if((a.y>scan)!=(b.y>scan) && n<int(xs.size()))
                    xs[n++]=a.x+(scan-a.y)*(b.x-a.x)/(b.y-a.y);
            }
            // Most scan lines have two crossings. Avoid a general sort in that case.
            for(int i=1;i<n;++i){double v=xs[i];int j=i;while(j&&xs[j-1]>v){xs[j]=xs[j-1];--j;}xs[j]=v;}
            for(int i=0;i+1<n;i+=2){
                int x0=std::clamp(int(std::ceil(xs[i]-.5)),0,image.width);
                int x1=std::clamp(int(std::ceil(xs[i+1]-.5)),0,image.width);
                auto row=image.pixels.begin()+y*image.width;
                cut.span(y,x0,x1,canopy,[&](int x0,int x1){
                mark(y,x0,x1);
                const unsigned alpha=c>>24;
                if(alpha>0&&alpha<255) {
                    for(int k=x0;k<x1;k++){
                        Color under=row[k];unsigned inv=255-alpha;
                        unsigned red=(((under>>16)&255)*inv+((c>>16)&255)*alpha)/255;
                        unsigned green=(((under>>8)&255)*inv+((c>>8)&255)*alpha)/255;
                        unsigned blue=((under&255)*inv+(c&255)*alpha)/255;
                        row[k]=0xff000000u|(red<<16)|(green<<8)|blue;
                    }
                }else std::fill(row+x0,row+x1,c|0xff000000u);
                });
            }
        }
    }
    void stroke(P a,P b,Color c,double thickness=1){
        // Crisp single-pixel diagonals and heavier posts/limbs use the same
        // local-pixel grid. There is no platform graphics driver dependency.
        if(thickness<=1.25){
            int x=int(std::lround(a.x)),y=int(std::lround(a.y)),x1=int(std::lround(b.x)),y1=int(std::lround(b.y));
            int dx=std::abs(x1-x),sx=x<x1?1:-1,dy=-std::abs(y1-y),sy=y<y1?1:-1,err=dx+dy;
            for(;;){
                if(x>=0&&x<image.width&&y>=0&&y<image.height){
                    cut.span(y,x,x+1,canopy,[&](int l,int r){image.pixels[y*image.width+x]=c|0xff000000u;mark(y,l,r);});
                }
                if(x==x1&&y==y1)break;
                const int e2=2*err;if(e2>=dy){err+=dy;x+=sx;}if(e2<=dx){err+=dx;y+=sy;}
            }
            return;
        }
        double dx=b.x-a.x,dy=b.y-a.y,len=std::hypot(dx,dy);
        if(len<.001)return;
        double nx=-dy/len*thickness*.5,ny=dx/len*thickness*.5;
        fill({{a.x+nx,a.y+ny},{b.x+nx,b.y+ny},{b.x-nx,b.y-ny},{a.x-nx,a.y-ny}},c);
    }
    void oval(P p,double rx,double ry,Color color){
        if(rx<=0||ry<=0)return;
        for(int y=std::max(0,int(std::ceil(p.y-ry-.5)));y<std::min(image.height,int(std::ceil(p.y+ry-.5)));y++){
            double dy=(y+.5-p.y)/ry;
            double half=rx*std::sqrt(std::max(0.,1-dy*dy));
            int a=std::max(0,int(std::ceil(p.x-half-.5))),b=std::min(image.width,int(std::ceil(p.x+half-.5)));
            if(a<b)cut.span(y,a,b,canopy,[&](int l,int r){
                std::fill_n(image.pixels.begin()+y*image.width+l,r-l,color|0xff000000u);mark(y,l,r);
            });
        }
    }
};
using Lens=engine::OrbitLens;
}
MapPoint mapProject(const Camera& c,int width,int height,double x,double y,double elevation){
    return Lens(c,width,height).at(x,y,elevation);
}
std::pair<int,int> mapPick(const Camera& c,int width,int height,double x,double y){
    return Lens(c,width,height).pick(x,y);
}
namespace {
struct Ground {
    static constexpr int scale=28, width=bw::W*scale,height=bw::H*scale;
    unsigned long long signature=0;
    std::vector<Color> pixels;
    // Bake only stationary substrate. Travel wear, crops, shelter stock,
    // foliage depletion and fire are painted from the live world each frame.
    std::array<Color,4> lastDyes{};
    void prepare(const bw::World& w,const studio::Palette& paint) {
        std::array<std::array<double,4>,bw::W*bw::H> cover{};
        unsigned long long key=1469598103934665603ull ^ unsigned(w.seed);
        for(int i=0;i<bw::W*bw::H;i++) {
            auto& t=w.tiles[i];auto& c=cover[i];
            c[0]=(t.kind=="water"||t.kind=="ford");
            c[1]=t.ground=="gravel";c[2]=t.ground=="loam";c[3]=t.ground=="sedge";
            key=(key ^ unsigned(c[0]+2*c[1]+4*c[2]+8*c[3]))*1099511628211ull;
        }
        const std::array<Color,4> dyes={paint.meadow[0],paint.meadow[1],paint.river[0],paint.river[1]};
        if(key==signature && lastDyes==dyes && !pixels.empty())return;
        lastDyes=dyes;
        signature=key;pixels.resize(width*height);
        auto sample=[&](int x,int y)->const auto&{
            return cover[std::clamp(y,0,bw::H-1)*bw::W+std::clamp(x,0,bw::W-1)];
        };
        for(int py=0;py<height;py++)for(int px=0;px<width;px++) {
            double x=(px+.5)/scale-.5,y=(py+.5)/scale-.5;
            int ix=int(std::floor(x)),iy=int(std::floor(y));
            double u=x-ix,v=y-iy;
            auto &a=sample(ix,iy),&b=sample(ix+1,iy),&c=sample(ix,iy+1),&d=sample(ix+1,iy+1);
            auto layer=[&](int k){return lerp(lerp(a[k],b[k],u),lerp(c[k],d[k],u),v);};
            double broad=field(w.seed,x*.38,y*.38,3),moss=field(w.seed,x*2.5,y*2.5,16);
            double grain=noise(w.seed,px,py,5);
            double shore=layer(0)+.085*(moss-.5);
            Color color=tint(paint.meadow[0],paint.meadow[1],broad*.70+moss*.30);
            const double soilBias=.10*(moss-.5);
            for(int mat=1;mat<4;mat++){
                double portion=std::clamp((layer(mat)+soilBias-.19)*1.75,0.,1.);
                if(portion>0){
                    Color soil=mat==1?tint(0x8c8169,0xb0a080,moss):
                               mat==2?tint(0x605e46,0x847759,moss):tint(0x798352,0x9a9a66,moss);
                    color=tint(color,soil,portion);
                }
            }
            if(shore>.17)color=tint(color,tint(0x877b61,0xb4a68a,moss),std::min(1.,(shore-.17)*5));
            if(shore>.37)color=tint(0xac9e80,0xc3b89a,moss);
            if(shore>.445)color=tint(0x839c8c,0x9dab96,moss);
            if(shore>.51){
                double depth=std::clamp((shore-.5)*2.17,0.,1.);
                Color deep=tint(paint.river[0],paint.river[1],broad*.62+moss*.38);
                color=tint(0x73958a,deep,depth);
                if(grain>.975)color=tint(color,0x9bae99,.28);
            }else if(grain>.935){
                color=tint(color,grain>.985?0xbeb992:0x424d3b,grain>.985?.20:.105);
            }
            pixels[py*width+px]=color|0xff000000u;
        }
    }
    void draw(Frame& f,const Lens& lens) const {
        f.clear(0x303c35);
        const double dx=lens.c/lens.along,dy=-lens.s/lens.along;
        for(int sy=0;sy<f.height;sy++){
            auto world=lens.ground(.5,sy+.5);double x=world.x+.5,y=world.y+.5;
            for(int sx=0;sx<f.width;sx++,x+=dx,y+=dy){
                auto& color=f.pixels[sy*f.width+sx];
                if(x>=0&&x<bw::W&&y>=0&&y<bw::H){
                    color=pixels[int(y*scale)*width+int(x*scale)];
                }else{
                    // The map sits on a low bank of soil. Unmapped ground has
                    // sparse, subdued hatching that stays fixed to world space.
                    double lipX=x-6*lens.z*lens.s/lens.rise,lipY=y-6*lens.z*lens.c/lens.rise;
                    int gx=int(std::floor(x*21)),gy=int(std::floor(y*21));
                    if(lipX>=0&&lipX<bw::W&&lipY>=0&&lipY<bw::H)
                        color=noise(5,gx,gy,9)>.75?0xff675e47u:0xff514f3du;
                    else{
                        double margin=std::max({-x,x-bw::W,-y,y-bw::H,0.});
                        double t=std::min(1.,margin*.72);
                        int tier=int(t*5);
                        static constexpr Color slate[]={0x414b3e,0x3d483c,0x39443a,0x364238,0x333e36,0x303c34};
                        color=slate[tier]|0xff000000u;
                        if(((gx+2*gy)%23)==0 && noise(12,gx/9,gy/3,1)>.60)color+=0x040503;
                    }
                }
            }
        }
    }
};
struct Painting {
    const studio::Palette& paint;
    Brush& b; const Lens& lens;const bw::World& w; const bw::Tile& t;
    double n(int k)const{return noise(w.seed,t.x,t.y,k);}
    P at(double x=0,double y=0,double h=0)const{return lens.at(t.x+x,t.y+y,h);}
    void face(std::initializer_list<V> verts,Color c)const{
        Poly pts;pts.reserve(verts.size());for(auto v:verts)pts.push_back(at(v.x,v.y,v.z));
        b.fill(pts,c);
    }
    void segment(V a,V z,Color c,double width=1)const{
        b.stroke(at(a.x,a.y,a.z),at(z.x,z.y,z.z),c,width*lens.z);
    }
    void shadow(double dx,double dy,double rx,double ry,Color color)const{
        Poly points;for(int i=0;i<10;++i){double angle=i*tau/10;points.push_back(at(dx+rx*std::cos(angle),dy+ry*std::sin(angle)));}
        b.fill(points,color);
    }
    void grass()const{
        for(int i=0;i<3;i++){
            auto root=at(n(20+i)*.92-.46,n(42+i)*.92-.46);
            double z=lens.z;
            if(t.ground=="gravel"){
                b.oval(root,(.8+1.9*n(66+i))*z,(.55+n(75+i))*z,i%2?0x817c68:0xb9ae8b);
            }else if(t.ground=="loam"){
                b.stroke(root,{root.x+2.8*z,root.y-.8*z},i%2?0x9c8a60:0x5a5940,.9*z);
            }else{
                double h=(1.7+3*n(70+i))*z;
                b.stroke(root,{root.x-1.7*z,root.y-h*.7},i%2?0x627448:0x828a56);
                b.stroke(root,{root.x+1.1*z,root.y-h},i%2?0x72804e:0xa2a16a);
            }
        }
        if(t.kind=="grass"&&t.traffic>=2){
            // Damp, scuffed footprints run between the centres that actually
            // received traffic. Broken edges let native grass show through.
            double radius=.057+.009*t.traffic;
            Color dust=t.traffic>=4?0x526c6048:0x346f654b;
            for(auto [dx,dy]:std::array<std::pair<int,int>,4>{{{1,0},{-1,0},{0,1},{0,-1}}}){
                const auto& adj=bw::get(w,t.x+dx,t.y+dy);
                if(adj.traffic<2 && adj.kind!="cabin" && adj.kind!="fire")continue;
                auto pos=[&](double along,double across){return V{dx*along-dy*across,dy*along+dx*across};};
                double bend=(n(311+dx+dy*2)-.5)*.077;
                face({pos(-.055,-radius*.46),pos(.14,-radius+bend),pos(.31,-radius*.54+bend),
                      pos(.50,-radius*.68),pos(.50,radius*.73),pos(.33,radius*.58+bend),
                      pos(.19,radius*1.21+bend),pos(.037,radius*.57)},dust);
                for(int i=0;i<4;i++){
                    double step=.038+i*.113+.018*n(321+i);
                    double side=((i%2?1:-1)*.032+bend)*(.6+n(329+i)*.4);
                    auto foot=pos(step,side);
                    face({pos(step-.025,side-.015),pos(step+.018,side-.017),
                          pos(step+.041,side+.006),pos(step-.012,side+.02)},
                         i%2?0x68694f:0x80755a);
                    if(i==2)segment({foot.x-.018,foot.y+radius},{foot.x+.016,foot.y+radius,1.3},0x87905f);
                }
            }
            for(int i=0;i<4;i++){
                double a=(n(78+i)-.5)*.23,c=(n(88+i)-.5)*.19;
                face({{a-.026,c},{a,c-.015},{a+.035,c+.006},{a+.012,c+.021}},0x887e60);
            }
        }
    }
    void water()const{
        for(int i=0;i<4;i++){
            double x=n(40+i)*.66-.33,y=n(55+i)*.68-.34,len=.07+.17*n(64+i);
            segment({x-.026,y-len},{x+.01,y+.016},i==0?0x8da99a:0x4b7370);
            segment({x+.01,y+.016},{x,y+len*.65},i==0?0x819e95:0x5c827b);
        }
        if(t.kind=="ford")for(int i=0;i<5;i++){
            double x=(i-2)*.165,y=(n(90+i)-.5)*.47,s=.061+.048*n(99+i);
            face({{x-s,y},{x-.5*s,y-.063},{x+s*.7,y-.044},{x+s,y+.052},{x-.03,y+.084}},0x64746a);
            face({{x-s,y,2},{x-.4*s,y-.063,2.2},{x+s*.75,y-.044,3},{x+s,y+.031,2},{x-.036,y+.05,2}},0xa2a48e);
        }
    }
    void plot()const{
        face({{-.45,-.44},{.45,-.43},{.44,.45},{-.45,.43}},0x614c37);
        for(double row:{-.29,-.08,.14,.32}){
            face({{-.40,row-.041},{.40,row-.041},{.40,row+.048},{-.40,row+.048}},0x45392d);
            segment({-.40,row+.059},{.40,row+.058},0xa1805a,1.2);
            for(double a:{-.31,-.11,.12,.32}){
                auto q=at(a,row);double z=lens.z, h=(w.turn>=t.ripe?5.3:1.9)*z;
                b.fill({{q.x-4*z,q.y-h*.82},{q.x-1.7*z,q.y-h},{q.x,q.y},{q.x+2*z,q.y-h},{q.x+4*z,q.y-h*.77},{q.x+z,q.y+.6*z}},
                     w.turn>=t.ripe?0x9aad62:0x839658);
            }
        }
    }
#include "birch.inc"
    void rock(double dx,double dy,double rad,double h,int salt)const{
        std::array<V,7> bottom,top;
        double angle=n(salt+4)*tau;
        for(int i=0;i<7;i++){
            double a=i*tau/7+angle,v=rad*(.73+.35*n(salt+19+i));
            double x=dx+std::cos(a)*v,y=dy+std::sin(a)*v*.80;
            bottom[i]={x,y};top[i]={lerp(x,dx,.22+.18*n(salt+i+26)),lerp(y,dy,.22),h*(.75+.25*n(salt+i+43))};
        }
        std::array<int,7> sequence{{0,1,2,3,4,5,6}};
        auto depth=[&](int i){auto a=bottom[i],d=bottom[(i+1)%7];return lens.depth(a.x+d.x,a.y+d.y);};
        std::sort(sequence.begin(),sequence.end(),[&](int a,int d){return depth(a)<depth(d);});
        for(int i:sequence){
            int j=(i+1)%7;auto a=bottom[i],d=bottom[j];double sun=(a.x+d.x)*.5-dx+(a.y+d.y)*.5-dy;
            face({a,d,top[j],top[i]},sun<-.04?0x888675:sun>.04?0x666e61:0x787e6e);
        }
        Poly cap;for(auto v:top)cap.push_back(at(v.x,v.y,v.z));
        b.fill(cap,n(salt+11)>.52?0xaaa792:0x999d88);
        V a=top[0],d=top[3],mid{lerp(a.x,d.x,.47)+.012,lerp(a.y,d.y,.47),lerp(a.z,d.z,.47)};
        segment(a,mid,0xbcbba5,.8);segment(mid,d,0xb8b7a1,.8);
    }
    void boulder()const{
        struct Slab{double x,y,r,h;int salt;};
        std::array<Slab,3> slabs{{{-.10,.048,.226+.091*n(70),6+7*n(72),55},
                                   {.13,-.09,.13+.061*n(73),3+5*n(74),93},
                                   {n(31)*.38-.19,.18,.073,2.4,108}}};
        std::sort(slabs.begin(),slabs.end(),[&](auto a,auto d){return lens.depth(a.x,a.y)<lens.depth(d.x,d.y);});
        for(auto q:slabs)rock(q.x,q.y,q.r,q.h,q.salt);
        if(t.left>=0&&t.left<9)for(int i=0;i<std::min(5,9-t.left);i++)
            rock(n(i+33)*.3-.15,.21+n(i+39)*.1,.034,1.2,i+49);
    }
    void reeds()const{
        const double z=lens.z;
        const int stock=bw::available(w,t);
        for(int i=0;i<12;i++){
            auto q=at((n(17+i)-.5)*.74,(n(38+i)-.5)*.68);
            if(i%3>=stock){
                // The remaining straw is attached to the original root of
                // each cut stem, so harvested patches remain recognisable.
                const double tipX=q.x+(.3-n(76+i))*.8*z,tipY=q.y-(2+2*n(i+61))*z;
                b.stroke(q,{tipX,tipY},0x847f57,1.5*z);
                b.oval({tipX,tipY},.9*z,.45*z,0xc4b784);
                continue;
            }
            double h=(7+15*n(i+61))*z,bend=(n(55+i)-.71)*8*z;
            b.stroke(q,{q.x+bend*.3,q.y-h*.53},i%2?0x69754d:0xbead75,1.4*z);
            b.stroke({q.x+bend*.3,q.y-h*.53},{q.x+bend,q.y-h},i%2?0x93975f:0xbead75,1.2*z);
            b.fill({q,{q.x+2*z,q.y-h*.48},{q.x+7*z,q.y-h*.62},{q.x+3*z,q.y-h*.34}},i%2?0x808d59:0xa0a16d);
            if(i%3==0)b.stroke({q.x+bend,q.y-h},{q.x+bend-.65*z,q.y-h-4.5*z},0x735c42,2.4*z);
        }
    }
    void bush()const{
        int stock=bw::available(w,t);double z=lens.z;
        for(int i=0;i<6;i++){
            auto q=at((n(40+i)-.5)*.58,(n(56+i)-.5)*.44,5+4*n(68+i));
            double r=(4.5+2.7*n(i+81))*z;double x=q.x,y=q.y;
            b.stroke(at(),q,0x6e5a3b,1.8*z);
            b.fill({{x-r,y},{x-.7*r,y-.5*r},{x-.24*r,y-.58*r},{x+.12*r,y-.82*r},
                    {x+.81*r,y-.5*r},{x+r,y+.22*r},{x+.25*r,y+.5*r},{x-.71*r,y+.33*r}},i%2?0x4a6041:0x596d42);
            b.stroke({x-.51*r,y-.48*r},{x-.15*r,y-.55*r},0x97a569,z);
            if(i<stock)for(int j=0;j<4;j++){
                b.oval({x+(j%2?2.1:-.7)*z+(j/2)*.65*z,y+(j/2)*1.9*z},1.25*z,1.55*z,j%2?0xbd6954:0x9f4d40);
            }
        }
    }
    void fire()const{
        double z=lens.z;P q=at();
        int fuel=bw::fuelLeft(w,t);
        if(fuel){
            shadow(0,0,.44,.34,0x1bb67f46);
            shadow(0,0,.325,.26,0x2cbf9057);
        }
        shadow(0,0,.224,.183,0x454237);
        for(int i=0;i<9;i++){
            double a=i*tau/9;auto stone=at(.218*std::cos(a),.185*std::sin(a));
            b.oval(stone,3*z,1.8*z,i%3?0x858370:0xaba18a);
            if(i%3==0)b.stroke({stone.x-1.2*z,stone.y-z},{stone.x+z,stone.y-z},0xc2bca1);
        }
        segment({-.134,-.094,1.6},{.134,.091,1.6},0x443831,4);
        segment({-.123,.084,2.4},{.105,-.086,2.4},0x37322e,3.8);
        segment({-.110,.08,3},{.087,-.073,3},fuel?0xbf713c:0x776452,1.5);
        if(fuel){
            double lean=std::sin(double(w.turn%13)*1.9)*1.9*z,h=(11+std::min(fuel,18)*.4)*z,x=q.x,y=q.y;
            b.fill({{x-5*z,y},{x-4*z,y-h*.54},{x-z+lean,y-h},{x+z,y-h*.46},{x+5*z,y-h*.76},
                    {x+5*z,y-z},{x+1.8*z,y+z}},0xe8803f);
            b.fill({{x-3*z,y},{x-.6*z,y-h*.58},{x+2.9*z,y-z},{x+z,y+z}},0xffe5a7);
            for(int i=0;i<2;i++)b.oval({x+(i*3-1)*z+lean,y-h-(i*3+3)*z},.85*z,1.05*z,0xd7ab6c);
        }
        if(t.fish){
            // The split stick rests on the rim. The actual fish stays attached
            // to these stones while its exposed side changes over the heat.
            auto fish=[&](double along,double across,double high){
                return V{along-.46*across,.46*along+across,high};
            };
            segment(fish(-.27,0,2.2),fish(.27,0,6.1),0x625440,1.9);
            segment(fish(-.27,0,3),fish(.27,0,6.8),0xb59e72,.85);
            const bool done=bw::roasted(*t.fish);
            const bool front=lens.depth(-.46,1)>0;
            const double side=front?1.:-1.;
            auto far=fish(-.008,-side*.044,6.3),near=fish(-.008,side*.045,6.2);
            auto ridge=fish(-.018,0,8.1),chin=fish(-.10,0,5.35);
            auto nose=fish(-.145,0,6.25),root=fish(.098,0,6.05);
            face({root,fish(.16,-.043,6.2),fish(.145,0,6.25),fish(.155,.046,7.5)},done?0x9d7249:0x7c9790);
            face({nose,far,root,ridge},done?0x9b7048:0x79958d);
            face({nose,ridge,root,near},done?0xbd8653:0xb5c1af);
            face({nose,near,root,chin},done?0xc99a65:0xcdd0b8);
            segment(fish(-.063,side*.021,7.25),fish(-.045,side*.037,6.12),done?0x765438:0x7b9286,.66);
            b.oval(at(-.12,.46*-.12,6.7),.66*z,.63*z,0x484d41);
        }
    }
    void cabin(bool occupied) const;
};
#include "cabin_art.hpp"
void settler(Brush& b,const Lens& l,double x,double y,const bw::Actor& actor,const Gait* gait,const studio::Palette& paint){
    // A small articulated cut-paper figure. The smock, satchel and haft follow
    // its last ground bearing when the camera passes the face or the back.
    const auto foot=l.at(x,y);
    const double z=l.z,phase=gait?gait->phase:0;
    const double dx=gait?gait->headingX:0,dy=gait?gait->headingY:1;
    const double length=std::max(1.,std::hypot(dx,dy));
    const double side=(dx*l.c-dy*l.s)/length,front=(dx*l.s+dy*l.c)/length;
    const double walk=std::sin(phase*tau),step=walk*1.65,lift=std::abs(walk)*.65;
    auto at=[&](double a,double h){return P{foot.x+a*z,foot.y+(h-lift)*z};};
    auto poly=[&](std::initializer_list<P> points,Color c){b.fill(Poly(points),c);};
    auto seam=[&](double ax,double ay,double bx,double by,Color c,double w){b.stroke(at(ax,ay),at(bx,by),c,w*z);};
    for(int k:{-1,1}){
        const double hip=k*2.3,ankle=hip+k*step+side*walk*.28;
        poly({at(hip-1.8,-11),at(hip+1.7,-11),at(ankle+1.4,-2),at(ankle-1.45,-2)},k<0?0x414638:0x525341);
        poly({at(ankle-1.45,-4.7),at(ankle+1.4,-4.5),at(ankle+1.6+side*.8,-1.8),
              at(ankle+1.7+side*1.5,-.45),at(ankle-1.8+side*.75,-.6)},0x493d30);
        seam(ankle-1,-3.8,ankle+.8,-4.05,0x89734f,.65);
    }
    poly({at(-3.9,-20.6),at(3.4,-20.8),at(5.1,-16.9),at(3.6,-14),at(4.6,-9.7),
          at(2.2,-9.0),at(-.6,-9.7),at(-4.9,-9.2),at(-4.2,-14.5),at(-5.7,-17.3)},paint.coat[1]);
    poly({at(-3.6,-19.4),at(-1.5,-20.1),at(.4,-14),at(-.6,-10.0),at(-3.8,-10.2)},paint.coat[2]);
    poly({at(2.1,-19.7),at(4,-18.4),at(3.4,-14.2),at(4.45,-10),at(2.1,-9.75),at(1.5,-14.3)},paint.coat[0]);
    seam(-3.9,-12,3.8,-12.4,0x574b38,1.05);
    const double sling=front<-.25?-1.:1.;
    seam(-3.3*sling,-19.9,3.4*sling,-11.9,0x524b38,1.55);
    seam(-3*sling,-20.0,3.7*sling,-12.0,0xab926a,.45);
    const double pouch=3.4*sling;
    poly({at(pouch-1.95,-13.4),at(pouch+1.9,-13.8),at(pouch+2.0,-10.15),
          at(pouch+.8,-9.5),at(pouch-1.9,-9.8)},0x674b35);
    poly({at(pouch-1.95,-13.5),at(pouch+1.9,-13.85),at(pouch+1.6,-12.1),
          at(pouch+.05,-11.6),at(pouch-1.6,-12)},0x9f7950);
    seam(pouch+.2,-12.15,pouch+.2,-11.55,0xc3a57a,.48);
    for(int k:{-1,1}){
        const double arm=k*(5.9+.20*step)+k*step*.69;
        seam(k*4.28,-18.2,arm,-12.1,k<0?(paint.coat[2]==0x9f855b?0x9b8057:paint.coat[2]):(paint.coat[1]==0x816947?0x826846:paint.coat[1]),3.2);
        seam(arm,-12.5,arm-k*.08,-11.45,0x6c6248,2.6);
        poly({at(arm-1,-11.6),at(arm+.95,-11.6),at(arm+1.2-k*.35,-9.25),
              at(arm+.35-k*.35,-8.5),at(arm-.65-k*.35,-8.9)},k<0?0xc5a57d:0xb89570);
    }
    if(bw::count(actor.bag,"axe")){
        const double hand=6.05+.88*step;
        seam(hand+.7,-7.4,hand+2.7,-16.1,0x5b4934,1.05);
        seam(hand+1.4,-11.1,hand+2.65,-15.8,0xb29666,.55);
        poly({at(hand+1.2,-16.5),at(hand+4.1,-17.4),at(hand+5.7,-16.7),
              at(hand+5.1,-14.6),at(hand+2.2,-15.1)},0x59645b);
        poly({at(hand+3.0,-16.6),at(hand+5.55,-16.8),at(hand+5.0,-14.65),
              at(hand+4.35,-15.25)},0xb3b5a3);
        seam(hand+2.0,-16.4,hand+2.4,-15.3,0xc1a06a,.8);
    }
    poly({at(-3.6,-20.5),at(-2.0,-22.0),at(2.2,-21.9),at(3.6,-20.3),
          at(.2,-18.7),at(-2.7,-18.6)},paint.scarf[0]);
    if(front>.15)poly({at(-1.1,-19.7),at(.8,-19.5),at(.05,-16.9),at(-1.7,-17.6)},paint.scarf[1]);
    const double headX=side*.55;
    auto h=[&](double a,double y){return at(headX+a,y);};
    poly({h(-3.2,-25.4),h(-2.4,-27.2),h(.2,-27.9),h(2.7,-26.7),
          h(3.15,-24.2),h(2.7+side*.4,-22.25),h(.9+side*.55,-20.9),
          h(-1.0,-21.1),h(-2.85,-22.65)},0xc2a17c);
    if(front>-.40){
        poly({h(side*.7-.7,-24.8),h(side*1.5+1.25,-24.5),h(side*1.4+1.25,-23.1),
              h(side*.8+.35,-22.35),h(side*.8-.55,-22.9)},0xd6b791);
        if(z>1.7){
            const int eye=side<0?-1:1;
            seam(headX+eye*1.0,-24.4,headX+eye*2.05,-24.5,0x665844,.5);
            seam(headX+side*.9+.1,-22.22,headX+side*.9+.85,-22.35,0x926e56,.45);
        }
    }
    const double fringeY=front<-.35?-21.85:-25.0;
    poly({h(-3.4,-23.8),h(-3.4,-26.2),h(-2.45,-27.35),h(.2,-28.35),h(2.65,-27.55),
          h(3.55,-25.9),h(3.25,fringeY+.65),h(1.6,fringeY+.22),h(.65,fringeY+.68),
          h(-.3,fringeY+.16),h(-1.8,fringeY+.46),h(-2.35,-23.5)},0x484438);
    poly({h(-2.9,-26.3),h(-1.7,-27.4),h(.4,-28.0),h(2.1,-27.45),
          h(.9,-27.0),h(-.5,-27.1),h(-1.1,-26.4)},0x70624b);
    if(z>2.){
        const double ear=side<0?2.62:-2.62;
        b.oval(h(ear,-23.65),.51*z,.72*z,0xb3916c);
        if(front>-.40){
            auto eye=[&](double offset){
                const double eyeX=headX+side*.56+offset;
                seam(eyeX-.35,-24.09,eyeX+.42,-24.13,0x725f48,.39);
                b.oval(at(eyeX+.11*side,-23.95),.27*z,.22*z,0x453d33);
            };
            if(side<.81)eye(-1.0);
            if(side>-.81)eye(.93);
            seam(headX+side*.85-.25,-22.13,headX+side*.85+.66,-22.22,0x966e51,.36);
        }
        for(int k:{-1,1}){
            const double hip=k*2.3,ankle=hip+k*step+side*walk*.28;
            seam(hip-.48,-8.35,ankle-.28,-6.2,0x68684e,.51);
            seam(ankle-.95,-3.52,ankle+.6,-3.71,0x574c36,.48);
            seam(k*4.62,-17.15,k*(5.08+.08*step),-15.26,k<0?0xb19768:0x9a8056,.6);
        }
    }
}

struct SceneCell {
    const bw::Tile* tile;
    double x,y,depth;
    bool visibleGround,insideCabin;
};

// Resolve outside/inside ordering against the real walls where a viewing
// ray crosses a footprint. The front half of a large cabin extends beyond
// its address in the navigation grid.
bool cabinInFront(const earthmire::scale::CabinShape& c,double dx,double dy,const Lens& lens){
    double first=0.,last=100.;
    auto intersect=[&](double x,double dir,double low,double high){
        if(std::abs(dir)<1e-8)return x>=low && x<=high;
        double t0=(low-x)/dir,t1=(high-x)/dir;
        if(t0>t1)std::swap(t0,t1);
        first=std::max(first,t0);last=std::min(last,t1);
        return first<last;
    };
    return intersect(dx,lens.s,c.xMin,c.xMax) && intersect(dy,lens.c,c.yMin,c.yMax);
}
bool wet(const bw::Tile& t){return t.kind=="water"||t.kind=="ford";}
}
void drawStudio(Frame& map,const bw::World& world,const bw::Actor& actor,const Camera& camera,
                   bw::Point selection,const std::vector<bw::Point>& route,const Gait* movement,ObjectPicks* picks,const studio::Study& study){
    if(map.width<=0||map.height<=0||camera.zoom<=0||camera.tilt<=0)return;
    static Ground substrate;
    substrate.prepare(world,study.colors());
    const Lens lens(camera,map.width,map.height);
    if(picks)picks->clear(map.width,map.height);
    Brush brush(map,picks);
    substrate.draw(map,lens);
    namespace scale=earthmire::scale;
    const double ax=movement?movement->x:actor.player.x, ay=movement?movement->y:actor.player.y;
    const double actorDepth=lens.depth(ax,ay),z=lens.z;
    std::vector<SceneCell> cells;cells.reserve(world.tiles.size());
    for(const auto& t:world.tiles){
        const auto foot=lens.at(t.x,t.y);
        double x=t.x,y=t.y;
        double left=48*z,right=48*z,above=35*z,below=32*z;
        if(study.hasProp(t))above=90*z;
        double depth=lens.depth(x,y);
        bool inside=false;
        if(t.kind=="tree"){
            const auto tree=scale::treeShape(world,t);
            x+=tree.offsetX;y+=tree.offsetY;
            depth=lens.depth(x,y);
            // A mature crown can enter the frame with its root many tiles
            // past the lower edge. Bound the projected crown, not the tile.
            const double radius=(tree.crownRadiusM+.2)*scale::unitsPerM;
            left=right=(radius+19)*z;
            above=(tree.heightM*scale::unitsPerM+radius*camera.pitch()+16)*z;
            below=(radius+24)*z;
        }else if(t.kind=="cabin"){
            const auto c=scale::cabinShape(world,t);
            const double dx=ax-x,dy=ay-y;
            inside=dx>c.xMin && dx<c.xMax && dy>c.yMin && dy<c.yMax;
            if(inside)depth=actorDepth-.001;
            else if(cabinInFront(c,dx,dy,lens))depth=std::max(depth,actorDepth+.002);
            left=right=61*z;below=42*z;
            above=((scale::ridgeHeightM+.1)*scale::unitsPerM+52*camera.pitch())*z;
        }
        if(foot.x+right<0 || foot.x-left>=map.width || foot.y+below<0 || foot.y-above>=map.height)continue;
        const bool ground=foot.x>=-61*z && foot.x<map.width+61*z && foot.y>=-42*z && foot.y<map.height+42*z;
        cells.push_back({&t,x,y,depth,ground,inside});
    }
    std::stable_sort(cells.begin(),cells.end(),[](const SceneCell& a,const SceneCell& b){return a.depth<b.depth;});
    for(const auto& cell:cells){
        if(!cell.visibleGround)continue;
        const auto& t=*cell.tile;
        Painting p{study.colors(),brush,lens,world,t};const auto& k=t.kind;
        if(wet(t)){p.water();continue;}
        p.grass();
        if(study.hasProp(t)){p.shadow(.08,.055,.23,.155,0x52333527);p.shadow(.01,.01,.17,.125,0x56343223);}
        if(k=="furrow")p.plot();
        if(k=="tree"){
            const auto tree=scale::treeShape(world,t);
            const double r=tree.crownRadiusM/scale::tileM,offset=.10*tree.heightM/scale::tileM;
            p.shadow(tree.offsetX+offset,tree.offsetY+offset*.49,r*.85,r*.64,0x33293a2a);
            p.shadow(tree.offsetX+offset*.88,tree.offsetY+offset*.42,r*.57,r*.43,0x29293a2a);
            const double root=tree.rootRadiusM/scale::tileM;
            p.shadow(tree.offsetX,tree.offsetY,1.6*root,1.4*root,0x663c3f2e);
        }else if(k=="boulder")p.shadow(.12,.08,.37,.195,0x543f4635);
        else if(k=="bush")p.shadow(.10,.07,.33,.19,0x4b3d4b32);
        else if(k=="cabin"){
            const auto c=scale::cabinShape(world,t);
            p.face({{c.xMin-.04,c.yMin-.04},{c.xMax+.20,c.yMin+.04},
                    {c.xMax+.24,c.yMax+.13},{c.xMin+.02,c.yMax+.12}},0x59414130);
        }else if(k=="fire")p.shadow(0,0,.40,.34,0x7d6d52);
    }
    auto actorFoot=lens.at(ax,ay);
    const auto shadowPoint=lens.at(ax+.13,ay+.07);
    auto groundShadow=[&](P centre,double rx,double ry,Color shade){
        Poly shape;
        for(int i=0;i<16;i++){double a=tau*i/16;shape.push_back({centre.x+rx*z*std::cos(a),centre.y+ry*z*std::sin(a)});}
        brush.fill(shape,shade);
    };
    groundShadow({lerp(actorFoot.x,shadowPoint.x,.52),lerp(actorFoot.y,shadowPoint.y,.52)},6.65,2.25,0x522c3429);
    groundShadow(actorFoot,5.2,1.24,0x622e342a);
    P from=actorFoot;
    for(auto pt:route){
        P to=lens.at(pt.x,pt.y);
        brush.stroke(from,to,0x625e46,2.8*z);brush.stroke(from,to,0xddd1a0,1.1*z);
        brush.oval(to,1.8*z,1.25*z,0xe4d4a6);from=to;
    }
    const auto& selected=bw::get(world,selection.x,selection.y);
    if(!selected.kind.empty()){
        Painting p{study.colors(),brush,lens,world,selected};
        double x0=-.49,x1=.49,y0=-.49,y1=.49;
        if(selected.kind=="tree" || selected.stump){
            const auto tree=scale::treeShape(world,selected);
            const double r=(tree.rootRadiusM+.23)/scale::tileM;
            x0=tree.offsetX-r;x1=tree.offsetX+r;y0=tree.offsetY-r;y1=tree.offsetY+r;
        }else if(selected.kind=="cabin"){
            const auto c=scale::cabinShape(world,selected);
            x0=c.xMin-.07;x1=c.xMax+.07;y0=c.yMin-.07;y1=c.yMax+.07;
        }
        std::array<V,4> c{{{x0,y0},{x1,y0},{x1,y1},{x0,y1}}};
        for(int i=0;i<4;i++){
            auto v=c[i],next=c[(i+1)%4],prev=c[(i+3)%4];
            const double extent=std::clamp(12./lens.along,.038,.18);
            const double width=std::clamp(lens.z*.75,1.,2.)/lens.z;
            p.segment(v,{lerp(v.x,next.x,extent),lerp(v.y,next.y,extent)},0xddce9c,width);
            p.segment(v,{lerp(v.x,prev.x,extent),lerp(v.y,prev.y,extent)},0xddce9c,width);
        }
    }
    const scene::Aperture body(map.height,actorFoot.x,actorFoot.y-14.3*z,9.1*z,17.5*z,actorDepth);
    const scene::Aperture work(map.height,actorFoot.x,actorFoot.y-10*z,65*z,(24.+46.*camera.pitch())*z,actorDepth);
    double tx=selection.x,ty=selection.y;
    if(selected.kind=="tree"){
        const auto t=scale::treeShape(world,selected);tx+=t.offsetX;ty+=t.offsetY;
    }
    const auto target=lens.at(tx,ty,selected.kind=="tree"?13.:5.);
    const scene::Aperture pinned(map.height,target.x,target.y,12.*z,15.*z,lens.depth(tx,ty));
    bool drawn=false;
    auto drawActor=[&](){
        brush.owner=ObjectPicks::self;
        settler(brush,lens,ax,ay,actor,movement,study.colors());
        brush.owner=0;drawn=true;
    };
    for(const auto& cell:cells){
        const auto& t=*cell.tile;const auto& k=t.kind;
        if(!drawn && cell.depth>actorDepth+.0001)drawActor();
        Painting p{study.colors(),brush,lens,world,t};
        const bool isPinned=t.x==selection.x && t.y==selection.y;
        if(k=="tree" || k=="cabin"){
            if(drawn && !cell.insideCabin)brush.cut.body=&body;
            if(k=="tree" && cell.depth>work.depth+.01){
                brush.cut.leaves=&work;
                // Through a low camera a distant tree's upper fork can fall
                // across the neighboring door just as readily as its leaves.
                // Nearby stems and roots keep their solid, clickable profile.
                brush.cut.overhead=cell.depth-work.depth>1.65;
            }
            if(!isPinned && !selected.kind.empty() && cell.depth>pinned.depth+.02)brush.cut.target=&pinned;
        }
        brush.owner=static_cast<std::uint16_t>(1+t.y*bw::W+t.x);
        if(study.hasProp(t))
            studio::drawProp(map,picks,lens,study.kit.prop,t.x,t.y,study.angle(),brush.owner);
        else if(k=="tree")p.birch(false);
        else if(k=="boulder")p.boulder();
        else if(k=="reeds")p.reeds();
        else if(k=="bush")p.bush();
        else if(k=="cabin")p.cabin(cell.insideCabin);
        else if(k=="fire")p.fire();
        else if(t.stump&&k=="grass")p.stump();
        brush.owner=0;brush.cut={};
    }
    if(!drawn)drawActor();
}

