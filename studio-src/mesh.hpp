#pragma once
#include "world_scale.hpp"
#include "local_files.hpp"
#include <stdexcept>
#include <string>
#include <sstream>
#include <map>

// The studio previews one small prop. Neither OBJ nor MTL chooses a path to open.
namespace studio {
using Ink=std::uint32_t;
struct Vertex {double x,y,z;};
struct Face {std::array<int,3> v; Ink color;};
struct Mesh {std::vector<Vertex> vertices; std::vector<Face> faces;};

using Sources=std::map<std::string,std::string>;
template<class F> void lines(const Sources& src,const std::string& file,F apply){
    std::istringstream stream(src.at(file));
    int n=0;
    for(std::string line;std::getline(stream,line);){
        ++n;
        std::istringstream row(line.substr(0,line.find('#')));
        std::string key;if(!(row>>key))continue;
        try{ apply(key,row); }
        catch(const std::exception& err){
            throw std::runtime_error(file+" line "+std::to_string(n)+" / "+err.what());
        }
    }
}
inline void require(bool ok,const std::string& msg){if(!ok)throw std::runtime_error(msg);}
inline Mesh loadMesh(const Sources& src){
    Mesh mesh;
    std::string name;
    std::map<std::string,Ink> materials;
    lines(src,"waypost.mtl",[&](const std::string& op,std::istringstream& s){
        if(op=="newmtl"){
            std::getline(s>>std::ws,name);name.erase(name.find_last_not_of(" \r\t")+1);
            require(!name.empty(),"material name missing");
        }
        if(op!="Kd")return;
        require(!name.empty(),"newmtl missing");
        Ink color=0;
        for(int k=0;k<3;k++){
            double x;require((s>>x) && x>=0 && x<=1,"Kd needs three values from 0 to 1");
            color=(color<<8)|Ink(std::round(x*255));
        }
        materials[name]=color;
    });
    Ink current=0xb7a481;
    lines(src,"waypost.obj",[&](const std::string& op,std::istringstream& s){
        if(op=="usemtl"){
            std::getline(s>>std::ws,name);name.erase(name.find_last_not_of(" \r\t")+1);
            require(materials.count(name),"missing Kd for "+name.substr(0,40));
            current=materials.at(name);
        }else if(op=="v"){
            Vertex p{};
            require((s>>p.x>>p.y>>p.z)&&std::hypot(p.x,p.z)<=1.50&&p.y>=-.2&&p.y<=4.,
                "use Y up, radius 1.5 m and height up to 4 m");
            require(mesh.vertices.size()<12000,"over 12000 vertices");
            mesh.vertices.push_back(p);
        }else if(op=="f"){
            int first=-1,prev=-1;size_t count=0;
            for(std::string ref;s>>ref;){
                std::string id=ref.substr(0,ref.find('/'));
                size_t len=0;int i=std::stoi(id,&len);
                require(len==id.size()&&i!=0,"bad face index");
                if(i>0)--i;else i+=int(mesh.vertices.size());
                require(i>=0 && i<int(mesh.vertices.size()),"face points outside mesh");
                if(!count)first=i;
                if(count>=2){
                    require(mesh.faces.size()<12000,"over 12000 triangles");
                    mesh.faces.push_back({{first,prev,i},current});
                }
                ++count;prev=i;
            }
            require(count>=3,"face needs at least three corners");
        }
    });
    require(!mesh.faces.empty(),"waypost.obj needs faces");
    return mesh;
}
inline Vertex minus(Vertex a,Vertex b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Ink shade(Ink color,Vertex a,Vertex b,Vertex c){
    const Vertex u=minus(b,a),v=minus(c,a);
    const Vertex n={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    const double len=std::hypot(n.x,n.y,n.z);
    const double strength=.76+.38*std::abs(-.46*n.x+.79*n.y+.4*n.z)/std::max(len,1e-10);
    Ink result=0xff000000;
    for(int bit:{0,8,16})result|=Ink(std::min(255.,std::round(((color>>bit)&255)*strength)))<<bit;
    return result;
}
// Orthographic projection and zoom share the original lens. The depth test
// applies inside this prop only. The settlement sorts whole objects by foot.
inline void drawProp(Frame& frame,ObjectPicks* picks,const engine::OrbitLens& lens,
                     const Mesh& mesh,int x,int y,double angle,std::uint16_t owner){
    using namespace earthmire::scale;
    struct Corner { double x,y,d; };
    const double co=std::cos(angle),si=std::sin(angle);
    std::vector<Corner> pixels; pixels.reserve(mesh.vertices.size());
    std::vector<Vertex> local; local.reserve(mesh.vertices.size());
    int x0=frame.width,x1=0,y0=frame.height,y1=0;
    for(auto v:mesh.vertices){
        Vertex r{v.x*co-v.z*si,v.y,v.x*si+v.z*co};local.push_back(r);
        const auto screen=lens.at(x+r.x/tileM,y+r.z/tileM,r.y*unitsPerM);
        pixels.push_back({screen.x,screen.y,lens.depth(r.x,r.z)+r.y*lens.rise/lens.along});
        x0=std::min(x0,int(std::floor(screen.x)));x1=std::max(x1,int(std::ceil(screen.x)));
        y0=std::min(y0,int(std::floor(screen.y)));y1=std::max(y1,int(std::ceil(screen.y)));
    }
    x0=std::max(x0,0);y0=std::max(y0,0);x1=std::min(x1,frame.width);y1=std::min(y1,frame.height);
    if(x1<=x0||y1<=y0)return;
    std::vector<float> depth(size_t(x1-x0)*(y1-y0),-1.e6f);
    for(const auto& face:mesh.faces){
        auto [i,j,k]=face.v;
        auto a=pixels[i],b=pixels[j],c=pixels[k];
        const double area=(b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y);
        if(std::abs(area)<1.e-8)continue;
        const int left=std::max(x0,int(std::floor(std::min({a.x,b.x,c.x}))));
        const int right=std::min(x1,int(std::ceil(std::max({a.x,b.x,c.x}))));
        const int top=std::max(y0,int(std::floor(std::min({a.y,b.y,c.y}))));
        const int low=std::min(y1,int(std::ceil(std::max({a.y,b.y,c.y}))));
        const Ink paint=shade(face.color,local[i],local[j],local[k]);
        for(int row=top;row<low;row++)for(int col=left;col<right;col++){
            double dx=col+.5-a.x,dy=row+.5-a.y;
            double u=(dx*(c.y-a.y)-dy*(c.x-a.x))/area;
            double v=(dy*(b.x-a.x)-dx*(b.y-a.y))/area;
            if(u< -1e-8 || v< -1e-8 || u+v>1.00000001)continue;
            auto& z=depth[(row-y0)*(x1-x0)+(col-x0)];
            const float d=float(a.d+(b.d-a.d)*u+(c.d-a.d)*v);
            if(d<z)continue;
            const auto pos=size_t(row)*frame.width+col;
            if(picks&&picks->owners[pos]==ObjectPicks::self)continue;
            z=d;frame.pixels[pos]=paint;if(picks)picks->owners[pos]=owner;
        }
    }
}
}
