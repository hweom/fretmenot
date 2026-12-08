#include "fretmenot/model.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>
using namespace bt;
namespace fs=std::filesystem;
static std::string read(const fs::path& p) {std::ifstream f(p);if(!f)throw std::runtime_error("Cannot read "+p.string());return {std::istreambuf_iterator<char>(f),{}};}
// Compare every model field independently of the serializer under test.
static std::string signature(const Song& s) {
    std::ostringstream o;o<<std::quoted(s.id)<<std::quoted(s.title)<<std::quoted(s.artist)<<std::quoted(s.key)<<s.bpm<<'/'<<s.meter.beats<<'/'<<s.meter.unit<<'/'<<s.capo.value_or(-1)<<'\n';
    for(auto& sec:s.sections) {o<<"section "<<std::quoted(sec.name)<<'\n';for(auto& b:sec.bars) {
        o<<"bar "<<b.bpm<<' '<<b.meter.beats<<' '<<b.meter.unit<<' '<<b.length.str()<<'\n';
        o<<"vocal "<<std::quoted(b.vocal.text)<<'\n';
        for(auto& a:b.vocal.anchors)o<<a.byte<<' '<<a.count<<' '<<a.pitch<<' '<<a.offset.str()<<' '<<(a.duration?a.duration->str():"none")<<' '<<a.tie<<'\n';
        for(auto& e:b.events)o<<int(e.kind)<<' '<<e.offset.str()<<' '<<e.duration.str()<<' '<<e.string<<' '<<e.fret<<' '<<std::quoted(e.text)<<'\n';
    }}
    for(auto& p:s.order)o<<"play "<<std::quoted(p.section)<<' '<<p.times<<'\n';return o.str();
}
int main(int argc,char** argv) {try {
    if(argc<2){std::cerr<<"Usage: convert-songs FILE.song [...]\nValidates all files first; retains originals as FILE.song.pre-cursor.bak.\n";return 2;}
    struct Change {fs::path path,backup;std::string before,after;};std::vector<Change> changes;
    for(int i=1;i<argc;++i) {
        fs::path path=argv[i];auto original=read(path);auto parsed=parse(original,path.string());
        if(!parsed){for(auto& e:parsed.errors)std::cerr<<e.str()<<'\n';return 1;}
        auto converted=serialize(parsed.song);auto check=parse(converted,path.string());
        if(!check || signature(check.song)!=signature(parsed.song))throw std::runtime_error("Conversion changed musical data: "+path.string());
        // Retain full-line source comments. The format's serializer intentionally
        // does not retain comments; migration keeps them below the version header.
        std::istringstream in(original);std::string line,comments;
        while(std::getline(in,line)) {auto start=line.find_first_not_of(" \t");if(start!=std::string::npos && (line[start]=='#' || line.compare(start,2,"//")==0))comments+=line+'\n';}
        converted.insert(converted.find('\n')+1,comments);
        if(converted==original)continue;
        fs::path backup=path.string()+".pre-cursor.bak";
        if(fs::exists(backup))throw std::runtime_error("Backup already exists; refusing to overwrite: "+backup.string());
        changes.push_back({path,backup,original,converted});
    }
    for(auto& c:changes)if(read(c.path)!=c.before)throw std::runtime_error("File changed during conversion: "+c.path.string());
    for(auto& c:changes) {
        std::ofstream backup(c.backup,std::ios::binary);backup<<c.before;backup.close();if(!backup)throw std::runtime_error("Backup write failed: "+c.backup.string());
        auto temporary=c.path.string()+".cursor.tmp";std::ofstream out(temporary,std::ios::binary);out<<c.after;out.close();if(!out)throw std::runtime_error("Write failed: "+temporary);
        fs::rename(temporary,c.path);std::cout<<"Converted "<<c.path.string()<<" (all musical fields unchanged)\n";
    }
    std::cout<<changes.size()<<" files converted.\n";return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;} }
