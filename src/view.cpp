#include "fretmenot/view.hpp"
#include "fretmenot/font.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
namespace bt {
Layout layout(size_t bars,size_t current,int width,int height,int perRow,Metrics m) {
    Layout l; l.width=width;l.height=height;
    if(perRow==1 && m.rowHeight==156)m.rowHeight=132;
    if(width<200 || height<m.headerHeight+m.footerHeight+m.rowHeight || perRow<1 || perRow>4 || !bars) return l;
    size_t rows=(height-m.headerHeight-m.footerHeight)/m.rowHeight;
    size_t capacity=rows*perRow;l.pages=(bars+capacity-1)/capacity;l.page=std::min(current,bars-1)/capacity;
    int cellWidth=(width-2*m.margin)/perRow;
    for(size_t i=l.page*capacity;i<std::min(bars,(l.page+1)*capacity);++i) {
        auto local=i-l.page*capacity;
        l.cells.push_back({{m.margin+int(local%perRow)*cellWidth,m.headerHeight+int(local/perRow)*m.rowHeight,cellWidth,m.rowHeight-12},i});
    }
    return l;
}
Canvas::Canvas(int w,int h):width(w),height(h),bits((w*h+7)/8,0){}
void Canvas::pixel(int x,int y,bool black) {
    if(x<0||y<0||x>=width||y>=height)return;
    auto bit=y*width+x;auto mask=uint8_t(1u<<(bit%8));
    if(black)bits[bit/8]|=mask;else bits[bit/8]&=uint8_t(~mask);
}
bool Canvas::pixel(int x,int y) const {if(x<0||y<0||x>=width||y>=height)return false;auto bit=y*width+x;return bits[bit/8]&(1u<<(bit%8));}
void Canvas::fill(Rect r,bool black) {for(int y=std::max(0,r.y);y<std::min(height,r.y+r.h);++y)for(int x=std::max(0,r.x);x<std::min(width,r.x+r.w);++x)pixel(x,y,black);}
void Canvas::box(Rect r,bool b,int t) {fill({r.x,r.y,r.w,t},b);fill({r.x,r.y+r.h-t,r.w,t},b);fill({r.x,r.y,t,r.h},b);fill({r.x+r.w-t,r.y,t,r.h},b);}
// Pre-rasterized Noto Sans glyphs at each size, drawn directly into the 1-bit panel.
void Canvas::text(int x,int y,const std::string& s,int scale,bool black,int maxWidth) {
    if(scale<1)return;int start=x;
    for(size_t i=0;i<s.size();) {
        const auto& g=fontGlyph(nextCodepoint(s,i),scale);
        if(x+g.advance>start+maxWidth)break;
        for(int row=0;row<g.height;++row)for(int col=0;col<g.width;++col) {
            int px=x+g.x+col;
            if(px>=start && px<start+maxWidth && fontPixel(g,col,row))pixel(px,y+g.y+row,black);
        }
        x+=g.advance;
    }
}
uint64_t Canvas::hash() const {uint64_t h=14695981039346656037ull;for(auto b:bits){h^=b;h*=1099511628211ull;}return h;}
static std::string fit(std::string s,int width,int scale) {
    if(textWidth(s,scale)<=width)return s;
    const std::string dots="...";
    if(textWidth(dots,scale)>width)return s.substr(0,textPrefix(s,width,scale));
    return s.substr(0,textPrefix(s,width-textWidth(dots,scale),scale))+dots;
}
static size_t wrappedPrefix(const std::string& text,int width) {
    size_t n=textPrefix(text,width,2);
    if(n<text.size()) {auto space=text.rfind(' ',n);if(space!=std::string::npos && space>0)n=space;}
    return n;
}
static int lyricLines(std::string text,int width) {
    int lines=0;
    while(!text.empty()) {
        ++lines;auto n=wrappedPrefix(text,width);if(!n)break;
        text.erase(0,n);while(!text.empty() && text.front()==' ')text.erase(0,1);
    }
    return lines;
}

struct VocalPiece {int x=0,row=0;std::string text;};
static std::vector<VocalPiece> vocalPieces(const Bar& b,int width,Lyrics mode) {
    std::vector<VocalPiece> pieces;
    if(b.vocal.text.empty())return pieces;
    if(mode!=Lyrics::Timeline) {
        std::string text=b.vocal.text;int row=0;
        while(!text.empty()) {size_t n=wrappedPrefix(text,width);if(!n)break;pieces.push_back({0,row++,text.substr(0,n)});text.erase(0,n);while(!text.empty() && text[0]==' ')text.erase(0,1);}
        return pieces;
    }
    std::vector<const VocalAnchor*> anchors;for(auto& a:b.vocal.anchors)if(a.count)anchors.push_back(&a);
    std::vector<size_t> starts;
    for(size_t i=0;i<anchors.size();++i) {
        size_t start=0;
        if(i) {
            start=anchors[i-1]->byte+anchors[i-1]->count;auto gap=b.vocal.text.rfind(' ',anchors[i]->byte);
            if(gap!=std::string::npos && gap>=anchors[i-1]->byte+anchors[i-1]->count)start=gap+1;
        }
        starts.push_back(start);
    }
    std::vector<int> ends;
    for(size_t i=0;i<anchors.size();++i) {
        auto& a=*anchors[i];size_t end=i+1<anchors.size()?starts[i+1]:b.vocal.text.size();
        std::string text=b.vocal.text.substr(starts[i],end-starts[i]);
        int x=int(width*a.offset.value()/b.length.value())-textWidth(b.vocal.text.substr(starts[i],a.byte-starts[i]),2);
        // Keep the vowel at its beat, including consonants extending into the left margin.
        int row=0;
        while(row<int(ends.size()) && x<ends[row]+3)++row;
        while(!text.empty()) {
            int available=width-x;size_t n=wrappedPrefix(text,available);
            if(!n){size_t byte=0;nextCodepoint(text,byte);n=byte;}
            if(row>=int(ends.size()))ends.resize(row+1,-10000);
            pieces.push_back({x,row,text.substr(0,n)});ends[row]=x+textWidth(text.substr(0,n),2);
            text.erase(0,n);while(!text.empty() && text.front()==' ')text.erase(0,1);
            if(!text.empty()){++row;x=0;while(row<int(ends.size()) && ends[row]>-10000)++row;}
        }
    }
    return pieces;
}
static int vocalInset(const Bar& b,int width) {
    for(auto& a:b.vocal.anchors)if(a.count && a.offset==Rational(0))
        return std::min(width/3,textWidth(b.vocal.text.substr(0,a.byte),2));
    return 0;
}
static int vocalRows(const std::vector<VocalPiece>& pieces) {int rows=0;for(auto& p:pieces)rows=std::max(rows,p.row+1);return rows;}
Layout songLayout(const Song& song,const std::vector<BarRef>& refs,size_t current,int width,int height,int perRow,Lyrics lyrics) {
    if(perRow!=1)return layout(refs.size(),current,width,height,perRow);
    Layout out;out.width=width;out.height=height;
    constexpr int top=84,bottomMargin=48,gap=8;
    int bottom=height-bottomMargin,cellWidth=width-40;
    if(refs.empty() || width<200 || bottom-top<40)return out;
    current=std::min(current,refs.size()-1);
    std::vector<Cell> page;int y=top;size_t pageNumber=0;bool selected=false;
    auto finish=[&]() {
        if(selected){out.cells=page;out.page=pageNumber;}
        ++pageNumber;page.clear();selected=false;y=top;
    };
    for(size_t i=0;i<refs.size();++i) {
        auto ref=refs[i];const auto& bar=song.sections[ref.section].bars[ref.bar];
        bool tabs=std::any_of(bar.events.begin(),bar.events.end(),[](auto& e){return e.kind==Kind::Tab;});
        int content=tabs?72:32;bool hasText=false;
        for(auto& e:bar.events) {
            if(e.kind!=Kind::Lyric && e.kind!=Kind::Note)continue;
            if(!hasText){content=tabs?80:40;hasText=true;}
            int offset=lyrics==Lyrics::Timeline?int((cellWidth-18)*e.offset.value()/bar.length.value()):0;
            int available=cellWidth-17-offset;
            content+=e.kind==Kind::Note?12:24*lyricLines(e.text,available);
        }
        if(!bar.vocal.anchors.empty()){if(!hasText)content=tabs?80:40;content+=24*vocalRows(vocalPieces(bar,cellWidth-18-vocalInset(bar,cellWidth-18),lyrics));}
        int rowHeight=std::min(content+gap,bottom-top);
        if(!page.empty() && y+rowHeight>bottom)finish();
        page.push_back({{20,y,cellWidth,rowHeight-gap},i});
        if(i==current)selected=true;
        y+=rowHeight;
    }
    if(!page.empty())finish();out.pages=pageNumber;return out;
}
static int wrap(Canvas& c,int x,int y,std::string s,int width,int lines,bool black) {
    if(width<1)return 0;int used=0;
    for(int i=0;i<lines && !s.empty();++i) {
        ++used;
        if(i==lines-1) {c.text(x,y,fit(s,width,2),2,black,width);break;}
        size_t n=wrappedPrefix(s,width);if(!n)return used-1;
        c.text(x,y,s.substr(0,n),2,black,width);s.erase(0,n);while(!s.empty()&&s.front()==' ')s.erase(0,1);y+=24;
    }
    return used;
}
Canvas render(const Song& s,const std::vector<BarRef>& refs,const Layout& l,size_t current,bool playing,Lyrics lyrics,double rate) {
    Canvas c(l.width,l.height);if(refs.empty()||current>=refs.size())return c;
    auto now=refs[current];auto& currentBar=s.sections[now.section].bars[now.bar];
    c.text(20,16,fit(s.title,l.width-(s.capo?150:40),3),3,true);
    if(s.capo) {
        // Six strings, frets and a thick clamp: compact monochrome capo pictogram.
        // Its geometry is symbolic; the adjacent number is the actual fret setting.
        int x=l.width-116, y=10;
        for(int string=0;string<6;++string)c.fill({x+3+string*5,y+3,1,29},true);
        for(int fret=0;fret<3;++fret)c.fill({x+3,y+3+fret*13,26,1},true);
        if(*s.capo>0) {c.fill({x,y+12,33,6},true);c.fill({x+30,y+15,3,8},true);}
        c.text(x+43,y,"CAPO",1,true);
        c.text(x+43,y+12,std::to_string(*s.capo),3,true);
    }
    int infoScale=l.width<600?1:2;
    c.text(20,49,fit(s.sections[now.section].name+"  /  BAR "+std::to_string(now.bar+1)+"  /  "+std::to_string(int(currentBar.bpm*rate))+" QPM",l.width-210,infoScale),infoScale,true);
    c.text(l.width-166,49,playing?"PLAYING":"PAUSED",2,true);c.fill({20,73,l.width-40,2},true);
    for(auto& cell:l.cells) {
        auto r=cell.bounds;auto ref=refs[cell.index];auto& b=s.sections[ref.section].bars[ref.bar];bool active=cell.index==current;
        if(r.w==l.width-40) {
            // One-bar rows prioritize lyrics: a 30px chord strip, then text.
            int inset=vocalInset(b,r.w-18),left=r.x+9+inset,usable=r.w-18-inset;
            auto xpos=[&](Rational at){return left+int(usable*at.value()/b.length.value());};
            c.fill({r.x,r.y,active?3:1,32},true);
            c.text(r.x+r.w-150,r.y+2,fit(std::to_string(ref.bar+1)+" "+s.sections[ref.section].name,150,1),1,true,150);
            c.fill({left,r.y+29,usable,1},true);
            for(int j=0;Rational(j)<b.length;++j)c.fill({xpos(j),r.y+27,1,5},true);
            c.fill({r.x+r.w-1,r.y+25,1,7},true);
            for(size_t i=0;i<b.events.size();++i) {
                auto& e=b.events[i];if(e.kind!=Kind::Chord)continue;
                int x=xpos(e.offset),available=r.x+r.w-8-x;
                for(size_t j=i+1;j<b.events.size();++j)if(b.events[j].kind==Kind::Chord){available=std::min(available,xpos(b.events[j].offset)-x-3);break;}
                c.text(x,r.y+11,fit(e.text,available,2),2,true,available);
            }
            bool tabs=std::any_of(b.events.begin(),b.events.end(),[](auto& e){return e.kind==Kind::Tab;});
            if(tabs) {
                for(int string=1;string<=6;++string)c.fill({left,r.y+34+string*6,usable,1},true);
                for(auto& e:b.events)if(e.kind==Kind::Tab) {
                    int x=xpos(e.offset),y=r.y+30+e.string*6;
                    c.fill({x-1,y-1,13,9},false);c.text(x,y,std::to_string(e.fret),1,true,12);
                }
            }
            int y=r.y+(tabs?80:40);
            for(auto& e:b.events) {
                if(e.kind!=Kind::Lyric && e.kind!=Kind::Note)continue;
                int x=lyrics==Lyrics::Timeline?xpos(e.offset):left;
                int available=r.x+r.w-8-x;
                if(e.kind==Kind::Note) {
                    if(y+7<=r.y+r.h)c.text(x,y,fit(e.text,available,1),1,true,available);
                    y+=12;
                } else {
                    int lines=std::max(0,(r.y+r.h-y)/24);
                    int budget=lyricLines(e.text,available);
                    if(lines>0)y+=24*wrap(c,x,y,e.text,available,std::min(lines,budget),true);
                }
            }
            for(auto& piece:vocalPieces(b,usable,lyrics)) {
                int py=y+piece.row*24;if(py+24<=r.y+r.h)c.text(left+piece.x,py,piece.text,2,true,usable-piece.x);
            }
            continue;
        }
        c.box({r.x,r.y,r.w,78},true,active?3:1);
        if(active)c.fill({r.x+1,r.y+1,r.w-2,21},true);
        c.text(r.x+7,r.y+7,std::to_string(ref.bar+1)+" "+fit(s.sections[ref.section].name,r.w-70,1),1,!active,r.w-14);
        c.text(r.x+r.w-38,r.y+7,std::to_string(b.meter.beats)+"/"+std::to_string(b.meter.unit),1,!active,32);
        int inset=vocalInset(b,r.w-18),usable=r.w-18-inset;auto xpos=[&](Rational at){return r.x+9+inset+int(usable*at.value()/b.length.value());};
        c.fill({r.x+9,r.y+65,usable,1},true);
        for(int j=0;Rational(j)<b.length;++j)c.fill({xpos(j),r.y+61,1,10},true);
        for(size_t i=0;i<b.events.size();++i) {
            auto& e=b.events[i];int x=xpos(e.offset);int available=r.x+r.w-6-x;
            if(e.kind==Kind::Chord) {
                for(size_t j=i+1;j<b.events.size();++j)if(b.events[j].kind==Kind::Chord){available=std::min(available,xpos(b.events[j].offset)-x-3);break;}
                int scale=lyrics==Lyrics::Inside?3:4;
                while(scale>1 && textWidth(e.text,scale)>available)--scale;
                c.text(x,r.y+(lyrics==Lyrics::Inside?25:29),fit(e.text,available,scale),scale,true,available);
                c.fill({x,r.y+56,2,12},true);
            }
        }
        bool tabs=std::any_of(b.events.begin(),b.events.end(),[](auto& e){return e.kind==Kind::Tab;});
        if(tabs) {
            for(int st=1;st<=6;++st)c.fill({r.x+9,r.y+80+st*9,usable,1},true);
            for(auto& e:b.events)if(e.kind==Kind::Tab) {int x=xpos(e.offset),y=r.y+77+e.string*9;c.fill({x-1,y-1,14,9},false);c.text(x,y,std::to_string(e.fret),1,true,14);}
        }
        int vocalY=r.y+(tabs?136:86);
        for(auto& piece:vocalPieces(b,usable,lyrics))if(vocalY+piece.row*24+24<=r.y+r.h)
            c.text(r.x+9+inset+piece.x,vocalY+piece.row*24,piece.text,2,true,usable-piece.x);
        for(size_t i=0;i<b.events.size();++i) {
            auto& e=b.events[i];if(e.kind!=Kind::Lyric && e.kind!=Kind::Note)continue;
            int x=lyrics==Lyrics::Timeline?xpos(e.offset):r.x+8;
            int y=r.y+(tabs?136:lyrics==Lyrics::Inside?49:86);
            int width=r.x+r.w-8-x;
            // Multiple phrases flow below each other; timeline mode preserves horizontal anchors.
            int previous=0;for(size_t j=0;j<i;++j)if(b.events[j].kind==e.kind)++previous;
            y+=previous*24;
            if(lyrics==Lyrics::Inside && !tabs) {c.fill({x,y,width,17},false);c.text(x,y,fit(e.text,width,1),1,true,width);}
            else if(tabs)c.text(x,y,fit(e.text,width,1),1,true,width);
            else wrap(c,x,y,e.text,width,previous?1:2,true);
        }
    }
    c.fill({20,l.height-42,l.width-40,1},true);
    if(l.width<600) {
        c.text(12,l.height-29,"< PREV",2,true);c.text(114,l.height-29,"RESTART",2,true);
        c.text(216,l.height-29,playing?"PAUSE":"PLAY",2,true);c.text(306,l.height-29,"NEXT >",2,true);
        c.text(408,l.height-29,std::to_string(l.page+1)+"/"+std::to_string(l.pages),1,true,l.width-416);
    } else {
    c.text(20,l.height-29,"< PREV",2,true);c.text(190,l.height-29,"RESTART",2,true);
    c.text(360,l.height-29,playing?"PAUSE":"PLAY",2,true);c.text(510,l.height-29,"NEXT >",2,true);
    c.text(l.width-106,l.height-27,std::to_string(l.page+1)+"/"+std::to_string(l.pages),2,true);
    }
    return c;
}
Application::Application(const Song& s,Display& d,int w,int h):song_(&s),display_(d),timeline(expand(s)),width(w),height(h){}
const Bar& Application::bar() const {auto r=timeline[current];return song_->sections[r.section].bars[r.bar];}
double Application::beat() const {return timeline.empty()?1:1+elapsed/seconds(bar())*bar().length.value();}
void Application::seek(size_t i){if(timeline.empty())return;current=std::min(i,timeline.size()-1);elapsed=0;draw();}
void Application::action(Action a) {
    if(a==Action::Power){sleeping=!sleeping;playing=false;draw(true);return;}
    if(sleeping || timeline.empty())return;
    switch(a) {
    case Action::Toggle:if(!playing && current==timeline.size()-1 && elapsed>=seconds(bar())){current=0;elapsed=0;}playing=!playing;break;
    case Action::Restart:current=0;elapsed=0;break;
    case Action::Previous:if(current)--current;elapsed=0;break;
    case Action::Next:if(current+1<timeline.size())++current;elapsed=0;break;
    case Action::PreviousSection:{auto occurrence=timeline[current].occurrence;while(current && timeline[current-1].occurrence==occurrence)--current;if(current){--current;auto prev=timeline[current].occurrence;while(current && timeline[current-1].occurrence==prev)--current;}elapsed=0;break;}
    case Action::NextSection:{auto occurrence=timeline[current].occurrence;size_t i=current;while(i<timeline.size() && timeline[i].occurrence==occurrence)++i;if(i<timeline.size())current=i;elapsed=0;break;}
    case Action::Slower:rate=std::max(.25,rate-.05);break;
    case Action::Faster:rate=std::min(2.0,rate+.05);break;
    case Action::Power:break;
    }
    draw();
}
void Application::tick(double dt) {
    if(!playing || sleeping || timeline.empty() || !std::isfinite(dt) || dt<=0)return;
    elapsed+=dt*rate;bool changed=false;
    while(elapsed+1e-9>=seconds(bar())) {
        if(current+1==timeline.size()){elapsed=seconds(bar());playing=false;changed=true;break;}
        elapsed-=seconds(bar());++current;changed=true;
    }
    if(changed)draw();
}
void Application::draw(bool full) {
    auto l=songLayout(*song_,timeline,current,width,height,perRow,lyrics);
    auto frame=render(*song_,timeline,l,current,playing,lyrics,rate);
    if(sleeping){frame=Canvas(width,height);const std::string label="FretMeNot sleep";frame.text((width-textWidth(label,4))/2,height/2,label,4,true);}
    display_.request(frame,full || l.page!=shownPage_?Refresh::Full:Refresh::Partial);shownPage_=l.page;
}
void Application::touch(int x,int y) {
    if(sleeping)return;
    if(y>=height-42){int scaled=x*800/width;if(scaled<160)action(Action::Previous);else if(scaled<330)action(Action::Restart);else if(scaled<490)action(Action::Toggle);else if(scaled<670)action(Action::Next);return;}
    auto l=songLayout(*song_,timeline,current,width,height,perRow,lyrics);for(auto& cell:l.cells)if(cell.bounds.contains(x,y)){seek(cell.index);return;}
}
}
