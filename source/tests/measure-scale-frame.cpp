// Measure the actual native window readback. Repaint its save and view to
// identify visible scene owners; count that owner's pixels only when the
// independently read window RGB agrees. This executable is a developer tool.
#include "../native/landscape.hpp"
#include "../native/local_files.hpp"
#include "../native/world_scale.hpp"
#include "../native/tree_scale.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

struct Extent {
    int count=0, left=std::numeric_limits<int>::max(), top=std::numeric_limits<int>::max();
    int right=-1,bottom=-1,painted=0;
    void add(int x,int y) {
        ++count;left=std::min(left,x);right=std::max(right,x);
        top=std::min(top,y);bottom=std::max(bottom,y);
    }
    void write() const {
        std::cout << "{\"painted_pixels\":" << painted << ",\"matching_window_pixels\":" << count << ",\"bounds_xyxy\":";
        if(count)std::cout << '[' << left << ',' << top << ',' << right << ',' << bottom << ']';
        else std::cout << "null";
        std::cout << '}';
    }
};
int main(int argc,char** argv) {
    if(argc!=8){std::cerr<<"measure-scale-frame WORLD.json settings.ini READBACK.ppm TREE_X TREE_Y CABIN_X CABIN_Y\n";return 2;}
    try{
        const auto world=bw::restore(local::read(argv[1]));
        const bw::Point tree{std::stoi(argv[4]),std::stoi(argv[5])},cabin{std::stoi(argv[6]),std::stoi(argv[7])};
        if(bw::get(world,tree.x,tree.y).kind!="tree"||bw::get(world,cabin.x,cabin.y).kind!="cabin")
            throw std::runtime_error("Subject does not exist in the earned world.");
        std::ifstream source(argv[3],std::ios::binary);
        std::string format;int w=0,h=0,channels=0;
        if(!(source>>format>>w>>h>>channels)||format!="P6"||channels!=255||w<1||w>4096||h<1||h>2160||source.get()!='\n')
            throw std::runtime_error("Unsupported native screenshot header.");
        std::vector<unsigned char> rgb(size_t(w)*h*3);
        if(!source.read(reinterpret_cast<char*>(rgb.data()),static_cast<std::streamsize>(rgb.size())) || source.peek()!=std::ifstream::traits_type::eof())
            throw std::runtime_error("Incomplete native screenshot.");
        const auto& actor=world.actors.at(bw::SETTLER);
        Camera camera;
        bool motion=true;
        local::loadView(argv[2],camera,motion);
        camera.focusX=actor.player.x;camera.focusY=actor.player.y;
        const Gait idle{camera.focusX,camera.focusY,0,0,1};
        engine::Viewport viewport(w,h);Frame frame(viewport.width,viewport.height);
        ObjectPicks owners;
        drawLandscape(frame,world,actor,camera,{-1,-1},{},&idle,&owners);
        const int treeId=1+tree.y*bw::W+tree.x, cabinId=1+cabin.y*bw::W+cabin.x;
        std::array<Extent,3> results{};
        size_t match=0;
        for(int y=0;y<h;++y){
            const int my=viewport.sampleY(y);
            for(int x=0;x<w;++x){
                const int mx=viewport.sampleX(x),owner=owners.read(mx,my);
                const auto screen=size_t(y*w+x)*3;
                const auto presented=(unsigned(rgb[screen])<<16)|(unsigned(rgb[screen+1])<<8)|unsigned(rgb[screen+2]);
                const bool same=(frame.pixels[my*frame.width+mx]&0xffffff)==presented;
                if(same)++match;
                const int subject=owner==ObjectPicks::self?0:owner==treeId?1:owner==cabinId?2:-1;
                if(subject<0)continue;
                auto& ex=results[subject];
                ++ex.painted;
                if(same)ex.add(x,y);
            }
        }
        const auto treeShape=earthmire::scale::treeShape(world,bw::get(world,tree.x,tree.y));
        const auto cabinShape=earthmire::scale::cabinShape(world,bw::get(world,cabin.x,cabin.y));
        const double grid=earthmire::scale::tileM;
        std::cout<<"{\"dimensions_m\":{\"settler_height\":"<<earthmire::scale::bodyHeightM
                 <<",\"birch_height\":"<<treeShape.heightM<<",\"birch_trunk_diameter\":"<<2*treeShape.trunkRadiusM
                 <<",\"birch_crown_envelope_diameter\":"<<2*treeShape.crownRadiusM
                 <<",\"cabin_floor_width\":"<<grid*(cabinShape.xMax-cabinShape.xMin)
                 <<",\"cabin_floor_depth\":"<<grid*(cabinShape.yMax-cabinShape.yMin)
                 <<",\"cabin_door_width\":"<<earthmire::scale::doorWidthM<<",\"cabin_door_height\":"<<earthmire::scale::doorHeightM
                 <<",\"cabin_wall_height\":"<<earthmire::scale::wallHeightM<<",\"cabin_ridge_height\":"<<earthmire::scale::ridgeHeightM<<'}';
        std::cout<<",\"window\":["<<w<<','<<h<<"],\"scene_raster\":["<<frame.width<<','<<frame.height
                 <<"],\"whole_window_rgb_matches\":"<<match<<",\"settler\":";
        results[0].write();std::cout<<",\"birch\":";results[1].write();std::cout<<",\"cabin\":";results[2].write();std::cout<<"}\n";
        if(double(match)/(w*h)<.985)throw std::runtime_error("Reference scene disagrees with native window.");
    }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
