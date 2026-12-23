#pragma once
#include "landscape.hpp"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace local {
namespace fs=std::filesystem;
inline fs::path installationDirectory() {
    // A packaged run enters through the private loader in lib/. The native
    // game binary is in bin/. Both paths identify the same installation.
    auto folder=fs::canonical("/proc/self/exe").parent_path();
    return folder.filename()=="lib" || folder.filename()=="bin" ? folder.parent_path() : folder;
}
inline std::string read(const fs::path& path, std::uintmax_t limit=16*1024*1024) {
    if(fs::file_size(path)>limit) throw std::runtime_error("File exceeds size limit: "+path.string());
    std::ifstream file(path,std::ios::binary);
    if(!file) throw std::runtime_error("Could not read "+path.string());
    std::ostringstream stream; stream<<file.rdbuf();
    if(file.bad()) throw std::runtime_error("Could not finish reading "+path.string());
    return stream.str();
}
inline void write(const fs::path& path,const std::string& bytes) {
    if(bytes.size()>16*1024*1024) throw std::runtime_error("Save exceeds the supported 16 MiB size.");
    const std::string pattern=path.string()+".tmp.XXXXXX";
    std::vector<char> name(pattern.begin(),pattern.end()); name.push_back(0);
    int fd=mkstemp(name.data());
    if(fd<0) throw std::runtime_error("Could not create save file: "+std::string(std::strerror(errno)));
    try {
        size_t pos=0;
        while(pos<bytes.size()) {
            ssize_t n=::write(fd,bytes.data()+pos,bytes.size()-pos);
            if(n<0 && errno==EINTR) continue;
            if(n<=0) throw std::runtime_error("Could not finish writing save.");
            pos+=static_cast<size_t>(n);
        }
        if(fsync(fd)<0) throw std::runtime_error("Could not sync save to disk.");
        int closed=close(fd); fd=-1;
        if(closed<0) throw std::runtime_error("Could not close the saved file.");
        fs::rename(name.data(),path);
        int dir=open(path.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);
        if(dir>=0) { (void)fsync(dir); close(dir); }
    } catch(...) { if(fd>=0)close(fd); unlink(name.data()); throw; }
}
struct Slot {
    fs::path dir; int lock=-1;
    explicit Slot(fs::path location):dir(fs::absolute(location)) {
        auto unavailable=[&](const std::string& reason) {
            return std::runtime_error("Cannot use save directory " + dir.string() + " (" + reason +
                "). Choose a writable folder on the external drive with --data-dir PATH.");
        };
        std::error_code error;
        fs::create_directories(dir,error);
        if(error) throw unavailable(error.message());
        if(faccessat(AT_FDCWD,dir.c_str(),W_OK|X_OK,AT_EACCESS)<0) throw unavailable(std::strerror(errno));
        lock=open((dir/".in-use").c_str(),O_RDWR|O_CREAT|O_CLOEXEC,0600);
        if(lock<0) throw unavailable(std::strerror(errno));
        if(flock(lock,LOCK_EX|LOCK_NB)<0) { close(lock); throw std::runtime_error("This save directory is already in use by Bellwether."); }
    }
    Slot(const Slot&)=delete; Slot& operator=(const Slot&)=delete;
    ~Slot(){ if(lock>=0)close(lock); }
    bw::World openWorld(std::string& status) const {
        const auto p=dir/"world.json";
        if(!fs::exists(p)) { status="Ready to settle"; return bw::fresh(); }
        try { auto world=bw::restore(read(p)); status="Homestead reopened"; return world; }
        catch(const std::exception&) {
            auto suffix=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
            fs::rename(p,dir/("world-unreadable-"+suffix+".json"));
            if(fs::exists(dir/"checkpoint.json")) {
                try { auto w=bw::restore(read(dir/"checkpoint.json")); write(p,bw::save(w)); status="Recovered from checkpoint"; return w; }
                catch(const std::exception&) {}
            }
            status="Unreadable save preserved. New homestead."; return bw::fresh();
        }
    }
};
inline void loadView(const fs::path& path,Camera& camera,bool& motion){
    std::ifstream s(path); double yaw,tilt,zoom; int m; std::string version;
    if(s>>version>>yaw>>tilt>>zoom>>m && version=="view1" && std::isfinite(yaw) && std::isfinite(tilt) && std::isfinite(zoom)) {
        camera.yaw=std::remainder(yaw,6.283185307179586);
        camera.tilt=std::clamp(tilt,Camera::minTilt,Camera::maxTilt); camera.zoom=std::clamp(zoom,Camera::minZoom,Camera::maxZoom); motion=(m!=0);
    }
}
inline void saveView(const fs::path& path,const Camera& c,bool motion){
    std::ostringstream s; s<<"view1 "<<std::setprecision(17)<<c.yaw<<" "<<c.tilt<<" "<<c.zoom<<" "<<motion<<"\n";
    write(path,s.str());
}
} // namespace local
