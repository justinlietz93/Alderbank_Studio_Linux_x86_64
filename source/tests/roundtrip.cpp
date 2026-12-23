#include "../native/world.hpp"
#include <iostream>
#include <iterator>
int main(int argc, char**) {
    try {
        std::string bytes((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
        auto world = bw::restore(bytes);
        if (argc>1) {
            for(int y=0;y<bw::H;++y) for(int x=0;x<bw::W;++x) std::cout<<bw::get(world,x,y).kind<<'\n';
        } else {
            const auto encoded=bw::save(world);
            if (bw::save(bw::restore(encoded)) != encoded) return 4;
            std::cout<<encoded;
        }
        return 0;
    } catch(const std::exception& err) {
        std::cerr<<err.what()<<'\n'; return 3;
    }
}
