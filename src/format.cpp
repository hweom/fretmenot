#include "fretmenot/model.hpp"
#include <algorithm>
#include <charconv>
#include <cctype>
#include <iomanip>
#include <functional>
#include <set>
#include <sstream>
namespace bt {
namespace {
bool integer(const std::string& s, int& n, int lo, int hi) {
    auto r = std::from_chars(s.data(),s.data()+s.size(),n);
    return r.ec == std::errc{} && r.ptr == s.data()+s.size() && n>=lo && n<=hi;
}
bool fraction(const std::string& s, Rational& r) {
    auto dot=s.find('.');
    if(dot!=std::string::npos) {
        // Parse fixed-point input exactly, without floating-point rounding.
        auto digits=s.size()-dot-1; int whole=0,part=0,scale=1;
        if(digits<1 || digits>3 || !integer(s.substr(0,dot),whole,0,1024) ||
           !integer(s.substr(dot+1),part,0,999)) return false;
        for(size_t i=0;i<digits;++i) scale*=10;
        if(whole==1024 && part!=0) return false;
        r={whole*scale+part,scale}; return true;
    }
    auto p=s.find('/'); int n=0,d=1;
    // Include exact canonical fractions produced by decimal input.
    if (!integer(s.substr(0,p),n,0,1024000)) return false;
    if (p!=std::string::npos && !integer(s.substr(p+1),d,1,1000)) return false;
    if(n>1024*d) return false;
    r={n,d}; return true;
}
bool meter(const std::string& s, Meter& m) {
    auto p=s.find('/');
    return p!=std::string::npos && integer(s.substr(0,p),m.beats,1,32) &&
        integer(s.substr(p+1),m.unit,1,32) && (m.unit & (m.unit-1))==0;
}
bool quoted(std::istringstream& in, std::string& s) {
    in >> std::ws; if (in.peek()!='"') return false;
    if (!(in >> std::quoted(s))) return false;
    return s.size()<=256 && s.find_first_of("\r\n") == std::string::npos;
}
bool end(std::istringstream& in) { in >> std::ws; return in.eof() || in.peek()=='#'; }
}
static ParseResult parseLegacy(const std::string& text, const std::string& source) {
    ParseResult r; auto& s=r.song; size_t line=0; bool version=false;
    std::set<std::string> metadata, names;
    std::vector<size_t> playLines;
    std::istringstream file(text); std::string raw;
    auto error=[&](const std::string& msg){r.errors.push_back({source,line,msg});};
    if (text.size()>1024*1024) { error("song exceeds 1 MiB limit"); return r; }
    while (std::getline(file,raw)) {
        ++line; std::istringstream in(raw); std::string op; in >> op;
        if (op.empty() || op[0]=='#') continue;
        if (!version) { std::string v; in>>v; if((op!="fretmenot" && op!="beattab") || (v!="1" && !(op=="fretmenot" && v=="2")) || !end(in)) {error("expected fretmenot 1 or 2 header"); return r;} version=true; continue; }
        if (op=="id" || op=="title" || op=="artist" || op=="key" || op=="tempo" || op=="time" || op=="capo") {
            if (!s.sections.empty() || !metadata.insert(op).second) {error("metadata must be unique and precede sections"); continue;}
            std::string v;
            if (op=="tempo" || op=="time") { in>>v; if(op=="tempo" ? !integer(v,s.bpm,20,400) : !meter(v,s.meter)) error("invalid " + op); }
            else if (op=="capo") {
                in>>v; int fret=0;
                if(!integer(v,fret,0,24)) error("capo must be an integer fret from 0 to 24");
                else s.capo=fret;
            }
            else if (!quoted(in,v) || v.empty()) error("expected nonempty quoted value");
            else if(op=="id") {
                if(v.size()>80 || v.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_.")!=std::string::npos) error("id must contain lowercase letters, digits, -, _ or .");
                s.id=v;
            } else if(op=="title") s.title=v; else if(op=="artist") s.artist=v; else s.key=v;
        } else if (op=="section") {
            std::string name;
            if(!quoted(in,name) || name.empty() || !names.insert(name).second || s.sections.size()>=128) {error("expected unique section name (maximum 128)");continue;}
            s.sections.push_back({name,{}});
        } else if (op=="bar") {
            if(s.sections.empty() || s.sections.back().bars.size()>=1024) {error("bar requires section; maximum 1024 bars per section");continue;}
            Bar b; b.meter=s.meter; b.bpm=s.bpm;
            // Changes inherit within a section, but every section begins from song defaults.
            if(!s.sections.back().bars.empty()) { b.meter=s.sections.back().bars.back().meter; b.bpm=s.sections.back().bars.back().bpm; }
            Rational len; bool explicitLen=false; std::string attr; std::set<std::string> attrs;
            while(in>>attr) {
                if(attr[0]=='#') break;
                auto p=attr.find('='); auto name=attr.substr(0,p); auto value=p==std::string::npos?"":attr.substr(p+1);
                if(!attrs.insert(name).second) {error("duplicate bar attribute");continue;}
                if(name=="time") { if(!meter(value,b.meter)) error("invalid bar meter"); }
                else if(name=="tempo") { if(!integer(value,b.bpm,20,400)) error("invalid bar tempo"); }
                else if(name=="length") {explicitLen=true; if(!fraction(value,len)) error("invalid bar length");}
                else error("unknown bar attribute: " + name);
            }
            b.length=explicitLen?len:Rational(b.meter.beats);
            if(!(Rational(0)<b.length) || Rational(b.meter.beats)<b.length) error("bar length must be positive and no longer than meter");
            s.sections.back().bars.push_back(b); continue;
        } else if (op=="chord" || op=="lyric" || op=="tab" || op=="note") {
            if(s.sections.empty() || s.sections.back().bars.empty()) {error("event requires a bar");continue;}
            auto& b=s.sections.back().bars.back(); Event e; std::string pos;
            e.kind=op=="chord"?Kind::Chord:op=="lyric"?Kind::Lyric:op=="tab"?Kind::Tab:Kind::Note;
            in>>pos; Rational beat;
            if(!fraction(pos,beat) || beat<Rational(1)) {error("beat must be an integer, decimal (up to 3 places), or fraction, starting at 1");continue;}
            e.offset=beat-Rational(1);
            if(!(e.offset<b.length)) {error("event starts outside bar");continue;}
            if(e.kind==Kind::Tab) {
                std::string st,fr,dur; in>>st>>fr>>dur;
                if(!integer(st,e.string,1,6) || !integer(fr,e.fret,0,24) || !fraction(dur,e.duration) || !(Rational(0)<e.duration) || b.length<e.offset+e.duration) {error("tab expects string 1..6, fret 0..24, positive duration fitting bar");continue;}
            } else if(!quoted(in,e.text) || e.text.empty()) {error("expected quoted event text");continue;}
            if(e.kind==Kind::Chord && e.text.size()>16) error("chord label exceeds 16 characters");
            for(auto& old:b.events) if(old.offset==e.offset && old.kind==e.kind && (e.kind!=Kind::Tab || old.string==e.string)) error("duplicate event at same beat");
            if(b.events.size()>=128) error("maximum 128 events per bar"); else b.events.push_back(e);
        } else if(op=="play") {
            Play p; std::string count;
            if(!quoted(in,p.section) || !(in>>count) || !integer(count,p.times,1,64)) {error("play expects quoted section and repeat count 1..64");continue;}
            s.order.push_back(p); playLines.push_back(line);
        } else error("unknown command: " + op);
        if(!end(in)) error("unexpected trailing text");
    }
    if(!version) error("missing fretmenot 1 header");
    for(auto key:{"id","title","artist","key","tempo","time"}) if(!metadata.count(key)) error(std::string("missing metadata: ")+key);
    if(s.sections.empty()) error("song has no sections");
    for(auto& sec:s.sections) {
        if(sec.bars.empty()) error("empty section: "+sec.name);
        for(auto& b:sec.bars) std::stable_sort(b.events.begin(),b.events.end(),[](auto& a,auto& z){return a.offset<z.offset || (a.offset==z.offset && (a.kind<z.kind || (a.kind==z.kind && a.string<z.string)));});
    }
    if(s.order.empty()) for(auto& sec:s.sections) s.order.push_back({sec.name,1});
    size_t total=0;
    for(size_t i=0;i<s.order.size();++i) {
        auto& p=s.order[i]; bool found=false;
        for(auto& sec:s.sections) if(sec.name==p.section) {found=true;total+=sec.bars.size()*p.times;}
        if(!found) r.errors.push_back({source,i<playLines.size()?playLines[i]:line,"unknown play section: "+p.section});
    }
    if(total>16384) error("expanded song exceeds 16384 bars");
    return r;
}
namespace {
std::string trim(const std::string& s) {
    auto first=s.find_first_not_of(" \t\r");
    return first==std::string::npos?"":s.substr(first,s.find_last_not_of(" \t\r")-first+1);
}
std::string quote(const std::string& s) {std::ostringstream o;o<<std::quoted(s);return o.str();}
std::string inlineText(const std::string& s) {
    std::string out;
    for(size_t i=0;i<s.size();++i) {
        char c=s[i];
        if(std::string("|<>+@{}[]\\").find(c)!=std::string::npos || (c=='/' && i+1<s.size() && s[i+1]=='/')) out+='\\';
        out+=c;
    }
    return out;
}
std::string number(Rational r) {
    // Prefer short exact decimals, retaining fractions for triplets and finer values.
    for(int scale:{1,10,100,1000}) if(scale%r.d==0) {
        auto n=r.n*(scale/r.d);if(scale==1)return std::to_string(n);
        std::string tail=std::to_string(n%scale);int digits=scale==10?1:scale==100?2:3;
        tail=std::string(digits-tail.size(),'0')+tail;
        while(!tail.empty() && tail.back()=='0')tail.pop_back();
        return std::to_string(n/scale)+(tail.empty()?"":"."+tail);
    }
    return r.str();
}
}

// Vocal bars share the explicit cursor with chords. Inferred anchors never move it.
static Vocal vocalBar(const std::string& src, Meter meter, Rational length,
                     const std::function<void(const std::string&)>& emit,
                     const std::function<void(const std::string&)>& error) {
    Vocal out; Rational cursor; size_t pending=0; bool occupied=false;
    auto space=[&](char c) {if(std::isspace(static_cast<unsigned char>(c))) {if(!out.text.empty() && out.text.back()!=' ')out.text+=' ';}else out.text+=c;};
    auto resolve=[&](Rational right) {
        size_t n=out.anchors.size()-pending;
        if(n && !(cursor<right)){error("unpinned vowels need space between timing pins");return;}
        for(size_t j=0;j<n;++j) {
            auto delta=right-cursor;int64_t den=int64_t(n)+(occupied?1:0);
            auto at=cursor+Rational(delta.n*int64_t(j+(occupied?1:0)),delta.d*den);
            if(at.d>1000 || at.n>1024000)error("inferred vowel precision exceeds denominator 1000; add timing pins");
            out.anchors[pending+j].offset=at;
        }
        pending=out.anchors.size();
    };
    auto move=[&](const std::string& token) {
        if(token.empty())return false;
        char op=token[0];auto value=token.substr(1);bool notes=!value.empty() && value.back()=='n';
        if(notes)value.pop_back();Rational amount;
        if((op!='@' && op!='+') || !fraction(value,amount) || (notes && op!='+')) {error("invalid vocal timing marker");return false;}
        if(notes)amount={amount.n*meter.unit,amount.d};
        auto at=op=='+'?cursor+amount:amount-Rational(1);
        if(at<cursor || length<at || at.d>1000 || at.n>1024000){error("vocal cursor must move forward within bar");return false;}
        resolve(at);cursor=at;occupied=false;return true;
    };
    auto duration=[&](std::string value,Rational& d) {
        bool notes=!value.empty() && value.back()=='n';if(notes)value.pop_back();
        if(!fraction(value,d))return false;if(notes)d={d.n*meter.unit,d.d};return Rational(0)<d;
    };
    size_t i=0;
    while(i<src.size()) {
        char c=src[i];
        if(src.compare(i,2,"//")==0)break;
        if(c=='\\') {if(++i==src.size()){error("dangling lyric escape");break;}space(src[i++]);continue;}
        if(c=='@' || c=='+') {
            size_t start=i++;while(i<src.size() && !std::isspace(static_cast<unsigned char>(src[i])) && std::string("<>[]{}+@").find(src[i])==std::string::npos)++i;
            if(!move(src.substr(start,i-start)))break;continue;
        }
        if(c=='<') {
            ++i;std::string label;bool closed=false;
            while(i<src.size()){char ch=src[i++];if(ch=='\\' && i<src.size())label+=src[i++];else if(ch=='>'){closed=true;break;}else label+=ch;}
            if(!closed){error("unclosed chord marker");break;}
            emit("chord "+(cursor+Rational(1)).str()+" "+quote(label));continue;
        }
        if(c=='{') {
            size_t start=++i;bool quoted=false,escape=false;
            for(;i<src.size();++i){char ch=src[i];if(escape){escape=false;continue;}if(ch=='\\'){escape=true;continue;}if(ch=='"')quoted=!quoted;if(ch=='}' && !quoted)break;}
            if(i==src.size()){error("unclosed inline event");break;}
            std::istringstream in(src.substr(start,i-start));++i;std::string op,rest;in>>op;std::getline(in,rest);
            if(op!="note" && op!="tab" && op!="lyric"){error("inline event must be note, tab, or lyric");break;}
            emit(op+" "+(cursor+Rational(1)).str()+rest);continue;
        }
        if(c=='[') {
            ++i;std::string vowel;bool closed=false;
            while(i<src.size()) {char ch=src[i++];if(ch=='\\' && i<src.size())vowel+=src[i++];else if(ch==']'){closed=true;break;}else vowel+=ch;}
            if(!closed || i==src.size() || src[i++]!='('){error("vowel expects [text](PITCH [@beat|+beats] [dur=beats] [tie])");break;}
            auto end=src.find(')',i);if(end==std::string::npos){error("unclosed vocal annotation");break;}
            std::istringstream in(src.substr(i,end-i));i=end+1;VocalAnchor a;std::string token;in>>a.pitch;
            size_t octave=1;if(a.pitch.size()>1 && (a.pitch[1]=='#' || a.pitch[1]=='b'))octave=2;
            int oct=0;if(a.pitch.empty() || a.pitch[0]<'A' || a.pitch[0]>'G' || !integer(a.pitch.substr(octave),oct,-1,9)){error("pitch must be A..G, optional #/b, and octave -1..9");break;}
            bool pinned=false,hasDuration=false;
            while(in>>token) {
                if(token[0]=='@' || token[0]=='+') {if(pinned){error("duplicate vowel timing pin");break;}pinned=true;if(!move(token))break;}
                else if(token.rfind("dur=",0)==0) {Rational d;if(hasDuration || !duration(token.substr(4),d)){error("invalid or duplicate vocal duration");break;}hasDuration=true;a.duration=d;}
                else if(token=="tie" && !a.tie)a.tie=true;
                else {error("unknown or duplicate vocal attribute: "+token);break;}
            }
            if(vowel.find_first_of(" \t\r\n[]")!=std::string::npos){error("vowel group cannot contain whitespace or brackets");break;}
            if(a.tie && !vowel.empty()){error("tie requires an empty continuation []");break;}
            a.byte=out.text.size();a.count=vowel.size();out.text+=vowel;a.offset=cursor;
            if(out.anchors.size()>=128){error("maximum 128 vocal anchors per bar");break;}
            out.anchors.push_back(a);
            if(pinned){pending=out.anchors.size();occupied=true;}
            continue;
        }
        if(c==']' || c=='>' || c=='}'){error("unexpected closing delimiter in vocal lyrics");break;}
        space(c);++i;
    }
    resolve(length);
    if(out.text.size()>4096)error("vocal text exceeds 4096 bytes per bar");
    while(!out.text.empty() && out.text.back()==' ')out.text.pop_back();
    for(auto& a:out.anchors)if(!a.count)a.byte=std::min(a.byte,out.text.size());
    for(size_t j=0;j<out.anchors.size();++j) {
        auto& a=out.anchors[j];
        if(!(a.offset<length))error("vowel starts outside bar");
        if(j && !(out.anchors[j-1].offset<a.offset))error("vocal onsets must be strictly increasing");
        if(a.duration && length<a.offset+*a.duration)error("vocal duration must fit bar; use [] with tie in next bar");
        if(j && out.anchors[j-1].duration && a.offset<out.anchors[j-1].offset+*out.anchors[j-1].duration)error("overlapping vocal durations");
    }
    return out;
}
static bool hasVowel(const std::string& s) {
    bool escape=false,quoted=false;int braces=0;
    for(char c:s) {if(escape){escape=false;continue;}if(c=='\\'){escape=true;continue;}
        if(braces && c=='"')quoted=!quoted;if(quoted)continue;
        if(c=='{')++braces;else if(c=='}')--braces;
        else if(!braces && c=='[')return true;
    }return false;
}
static size_t barEnd(const std::string& s,size_t i) {
    bool escape=false,quoted=false;int braces=0;
    for(;i<s.size();++i) {char c=s[i];if(escape){escape=false;continue;}if(c=='\\'){escape=true;continue;}
        if(braces && c=='"')quoted=!quoted;if(quoted)continue;
        if(c=='{')++braces;else if(c=='}')--braces;
        if(!braces && (c=='|' || s.compare(i,2,"//")==0))return i;
    }return i;
}

ParseResult parse(const std::string& text,const std::string& source) {
    if(text.size()>1024*1024)return parseLegacy(text,source);
    std::ostringstream expanded;std::vector<size_t> lines;std::vector<Diagnostic> errors;
    size_t line=0;Meter defaults,active;Rational length=4,cursor;
    int version=1;size_t barCount=0;struct PendingVocal {size_t bar,line;Vocal vocal;};std::vector<PendingVocal> vocals;
    auto emit=[&](const std::string& value){expanded<<value<<'\n';lines.push_back(line);};
    auto error=[&](const std::string& message){errors.push_back({source,line,message});};
    // Track only the context needed for cursor arithmetic; the legacy validator
    // remains authoritative for bar attributes, event bounds and song structure.
    auto observe=[&](const std::string& value) {
        std::istringstream in(value);std::string op;in>>op;
        if(op=="fretmenot"){std::string v;in>>v;if(v=="2")version=2;}
        if(op=="time") {std::string v;in>>v;meter(v,defaults);active=defaults;}
        if(op=="section")active=defaults;
        if(op=="bar") {
            ++barCount;std::string attr;Rational explicitLength;bool hasLength=false;
            while(in>>attr) {
                if(attr[0]=='#')break;
                if(attr.rfind("time=",0)==0)meter(attr.substr(5),active);
                if(attr.rfind("length=",0)==0)hasLength=fraction(attr.substr(7),explicitLength);
            }
            length=hasLength?explicitLength:Rational(active.beats);cursor=0;
        }
    };
    std::istringstream input(text);std::string raw;
    while(std::getline(input,raw)) {
        ++line;auto cleaned=trim(raw);
        if(cleaned.rfind("//",0)==0){emit("#"+cleaned.substr(2));continue;}
        if(cleaned.empty() || cleaned[0]!='|') {observe(raw);emit(raw);continue;}
        size_t i=0;
        auto skip=[&](){while(i<cleaned.size() && std::isspace(static_cast<unsigned char>(cleaned[i])))++i;};
        auto position=[&](){return (cursor+Rational(1)).str();};
        while(i<cleaned.size()) {
            skip();if(i==cleaned.size() || cleaned.compare(i,2,"//")==0)break;
            char c=cleaned[i];
            if(c=='|') {
                ++i;skip();std::string attrs;
                if(i<cleaned.size() && cleaned[i]=='{') {
                    auto end=cleaned.find('}',i+1);
                    auto body=trim(cleaned.substr(i+1,end==std::string::npos?end:end-i-1));
                    if(body.rfind("time=",0)==0 || body.rfind("tempo=",0)==0 || body.rfind("length=",0)==0) {
                        if(end==std::string::npos){error("unclosed bar attributes");break;}
                        attrs=" "+body;i=end+1;
                    }
                }
                observe("bar"+attrs);emit("bar"+attrs);
                auto stop=barEnd(cleaned,i);auto body=cleaned.substr(i,stop-i);
                if(version==2 && hasVowel(body)) {
                    vocals.push_back({barCount,line,vocalBar(body,active,length,emit,error)});i=stop;
                }
                continue;
            }
            if(c=='+' || c=='@') {
                auto start=++i;
                while(i<cleaned.size() && !std::isspace(static_cast<unsigned char>(cleaned[i])) && std::string("|<>{}+@").find(cleaned[i])==std::string::npos)++i;
                auto token=cleaned.substr(start,i-start);bool noteValue=!token.empty() && token.back()=='n';
                if(noteValue)token.pop_back();Rational amount;
                if(!fraction(token,amount) || (noteValue && c!='+')) {error("invalid cursor marker: use +beats, @beat, or +1/8n");break;}
                if(noteValue)amount={amount.n*active.unit,amount.d};
                auto next=c=='+'?cursor+amount:amount-Rational(1);
                if(next<cursor || length<next || next.n>1024000 || next.d>1000) {error("cursor must move forward within the bar (precision denominator <=1000)");break;}
                cursor=next;continue;
            }
            if(c=='<') {
                ++i;std::string chord;bool closed=false;
                while(i<cleaned.size()) {
                    char v=cleaned[i++];
                    if(v=='\\') {if(i==cleaned.size())break;chord+=cleaned[i++];}
                    else if(v=='>'){closed=true;break;}else chord+=v;
                }
                if(!closed){error("unclosed chord marker");break;}
                emit("chord "+position()+" "+quote(chord));continue;
            }
            if(c=='{') {
                auto start=++i;bool quoted=false,escaped=false,closed=false;
                for(;i<cleaned.size();++i) {
                    char v=cleaned[i];if(escaped){escaped=false;continue;}
                    if(v=='\\'){escaped=true;continue;}if(v=='"')quoted=!quoted;
                    if(v=='}' && !quoted){closed=true;break;}
                }
                if(!closed){error("unclosed inline event");break;}
                std::istringstream body(cleaned.substr(start,i-start));++i;std::string op,rest;body>>op;std::getline(body,rest);
                if(op!="note" && op!="tab" && op!="lyric"){error("inline event must be note, tab, or lyric");break;}
                emit(op+" "+position()+rest);continue;
            }
            if(c=='>' || c=='}'){error("unexpected closing delimiter; escape literal delimiters with backslash");break;}
            std::string lyric;bool bad=false;
            while(i<cleaned.size()) {
                char v=cleaned[i];
                if(v=='\\') {++i;if(i==cleaned.size()){error("dangling lyric escape");bad=true;break;}lyric+=cleaned[i++];continue;}
                if(std::string("|<>+@{}").find(v)!=std::string::npos || cleaned.compare(i,2,"//")==0)break;
                lyric+=v;++i;
            }
            if(bad)break;lyric=trim(lyric);
            if(!lyric.empty())emit("lyric "+position()+" "+quote(lyric));
        }
    }
    auto result=parseLegacy(expanded.str(),source);
    for(auto& d:result.errors)if(d.line && d.line<=lines.size())d.line=lines[d.line-1];
    size_t ordinal=0,vi=0;
    bool hasSyllable=false;std::optional<VocalAnchor> previous;
    for(auto& sec:result.song.sections) {for(auto& bar:sec.bars) {
        ++ordinal;
        if(vi<vocals.size() && vocals[vi].bar==ordinal) {
            auto& item=vocals[vi++];bar.vocal=std::move(item.vocal);
            for(auto& a:bar.vocal.anchors) {
                if(!a.count && !hasSyllable)result.errors.push_back({source,item.line,"vocal continuation requires an earlier syllable in source order"});
                if(a.tie) {
                    bool adjacent=previous && previous->duration && previous->pitch==a.pitch && previous->offset+*previous->duration==a.offset;
                    if(!adjacent)result.errors.push_back({source,item.line,"tie requires adjacent same-pitch notes with explicit previous duration"});
                }
                if(a.count)hasSyllable=true;previous=a;
            }
        }
        if(previous)previous->offset=previous->offset-bar.length;
    }}
    result.errors.insert(result.errors.end(),errors.begin(),errors.end());
    return result;
}
std::string serialize(const Song& s) {
    std::ostringstream o;bool vocals=false;for(auto& section:s.sections)for(auto& bar:section.bars)vocals=vocals || !bar.vocal.anchors.empty();
    o<<"fretmenot "<<(vocals?2:1)<<"\nid "<<std::quoted(s.id)<<"\ntitle "<<std::quoted(s.title)<<"\nartist "<<std::quoted(s.artist)<<"\nkey "<<std::quoted(s.key)<<"\ntempo "<<s.bpm<<"\ntime "<<s.meter.beats<<'/'<<s.meter.unit<<'\n';
    if(s.capo) o<<"capo "<<*s.capo<<'\n';
    for(auto& sec:s.sections) {
        o<<"\nsection "<<std::quoted(sec.name)<<'\n';
        Meter previousMeter=s.meter;int previousBpm=s.bpm;
        for(auto& b:sec.bars) {
            o<<'|';std::string attrs;
            if(b.meter.beats!=previousMeter.beats || b.meter.unit!=previousMeter.unit)attrs+=" time="+std::to_string(b.meter.beats)+"/"+std::to_string(b.meter.unit);
            if(b.bpm!=previousBpm)attrs+=" tempo="+std::to_string(b.bpm);
            if(!(b.length==Rational(b.meter.beats)))attrs+=" length="+number(b.length);
            if(!attrs.empty())o<<" {"<<attrs.substr(1)<<'}';
            previousMeter=b.meter;previousBpm=b.bpm;Rational cursor;
            if(!b.vocal.anchors.empty()) {
                size_t ei=0,byte=0;
                auto event=[&](const Event& e) {
                    o<<"@"<<number(e.offset+Rational(1));
                    if(e.kind==Kind::Chord)o<<"<"<<inlineText(e.text)<<">";
                    else if(e.kind==Kind::Note)o<<"{note "<<quote(e.text)<<'}';
                    else if(e.kind==Kind::Tab)o<<"{tab "<<e.string<<' '<<e.fret<<' '<<number(e.duration)<<'}';
                    else o<<"{lyric "<<quote(e.text)<<'}';
                };
                o<<' ';
                for(auto& a:b.vocal.anchors) {
                    while(ei<b.events.size() && !(a.offset<b.events[ei].offset))event(b.events[ei++]);
                    o<<inlineText(b.vocal.text.substr(byte,a.byte-byte));
                    o<<'['<<inlineText(b.vocal.text.substr(a.byte,a.count))<<"]("<<a.pitch<<" @"<<number(a.offset+Rational(1));
                    if(a.duration)o<<" dur="<<number(*a.duration);if(a.tie)o<<" tie";
                    o<<')';byte=a.byte+a.count;
                }
                o<<inlineText(b.vocal.text.substr(byte));
                while(ei<b.events.size())event(b.events[ei++]);
                o<<'\n';continue;
            }
            for(auto& e:b.events) {
                if(!(e.offset==cursor)) {
                    auto delta=e.offset-cursor;
                    if(delta.d<=1000 && delta.n<=1024000)o<<" +"<<number(delta);
                    else o<<" @"<<number(e.offset+Rational(1));
                    cursor=e.offset;
                }
                if(e.kind==Kind::Chord)o<<" <"<<inlineText(e.text)<<'>';
                else if(e.kind==Kind::Lyric) {
                    if(trim(e.text)==e.text)o<<' '<<inlineText(e.text);
                    else o<<" {lyric "<<quote(e.text)<<'}';
                } else if(e.kind==Kind::Note)o<<" {note "<<quote(e.text)<<'}';
                else o<<" {tab "<<e.string<<' '<<e.fret<<' '<<number(e.duration)<<'}';
            }
            o<<'\n';
        }
    }
    o<<'\n';for(auto& p:s.order) o<<"play "<<std::quoted(p.section)<<' '<<p.times<<'\n';
    return o.str();
}
}
