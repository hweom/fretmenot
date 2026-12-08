#include "fretmenot/library.hpp"
#include "fretmenot/eink.hpp"
#include "fretmenot/font.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <cstdlib>
using namespace bt;
int checks=0;
#define CHECK(x) do {++checks;if(!(x)){std::cerr<<__FILE__<<':'<<__LINE__<<": " #x "\n";std::exit(1);}}while(false)
static std::string header="fretmenot 1\nid \"test\"\ntitle \"Test\"\nartist \"Original\"\nkey \"C\"\ntempo 120\ntime 4/4\n";
struct RecordingDisplay:Display {int full=0,partial=0;Canvas last;void request(const Canvas& c,Refresh m)override{last=c;if(m==Refresh::Full)++full;else ++partial;}};
int main() {
    CHECK(Rational(2,6)==Rational(1,3));CHECK(Rational(1,3)+Rational(2,3)==Rational(1));
    // Size-specific proportional glyphs, UTF-8 boundaries, and pixel clipping.
    CHECK(textWidth("iii",2)<textWidth("WWW",2));
    CHECK(fontGlyph(',',2).codepoint==',');CHECK(fontGlyph(0xe9,2).codepoint==0xe9);
    CHECK(fontGlyph(0x416,2).codepoint==0x416);CHECK(fontGlyph(0x1f600,2).codepoint=='?');
    std::string unicode=u8"éЖ";size_t byte=0;
    CHECK(nextCodepoint(unicode,byte)==0xe9 && byte==2);
    CHECK(nextCodepoint(unicode,byte)==0x416 && byte==4);
    CHECK(textPrefix(unicode,fontGlyph(0xe9,2).advance,2)==2);
    CHECK(textPrefix(unicode,fontGlyph(0xe9,2).advance-1,2)==0);
    std::string invalidUtf8="\xff\xc0x";byte=0;
    CHECK(nextCodepoint(invalidUtf8,byte)=='?' && byte==1);
    CHECK(nextCodepoint(invalidUtf8,byte)=='?' && byte==2);
    CHECK(nextCodepoint(invalidUtf8,byte)=='x' && byte==3);
    Canvas clipped(100,40);clipped.text(10,5,"Wide text",2,true,25);bool hasInk=false;
    for(int y=0;y<40;++y)for(int x=0;x<100;++x) {
        if(x<10 || x>=35)CHECK(!clipped.pixel(x,y));else hasInk=hasInk||clipped.pixel(x,y);
    }
    CHECK(hasInk);
    // The larger glyph has real single-pixel detail, not duplicated 2x2 cells.
    const auto& glyph=fontGlyph('S',2);bool fineDetail=false;
    for(int y=0;y+1<glyph.height;y+=2)for(int x=0;x+1<glyph.width;x+=2)
        fineDetail=fineDetail || fontPixel(glyph,x,y)!=fontPixel(glyph,x+1,y) || fontPixel(glyph,x,y)!=fontPixel(glyph,x,y+1);
    CHECK(fineDetail);
    Library lib;lib.scan("songs");CHECK(lib.errors.empty());CHECK(lib.entries.size()==16);CHECK(lib.search("AMBER").size()==1);CHECK(lib.search("FretMeNot originals").size()==3);
    for(auto& entry:lib.entries){auto saved=serialize(entry.song);auto p=parse(saved);CHECK(p);CHECK(saved==serialize(p.song));CHECK(!expand(p.song).empty());}
    auto good=parse(header+"section \"A\"\nbar\nchord 1 \"C\"\nchord 5/2 \"G\"\nbar length=1\nchord 1 \"F\"\nplay \"A\" 2\n");CHECK(good);
    CHECK(good.song.sections[0].bars[0].events[1].offset==Rational(3,2));CHECK(expand(good.song).size()==4);
    auto legacyHeader=header;legacyHeader.replace(0,9,"beattab");
    auto legacy=parse(legacyHeader+"section \"A\"\n| <C> +0.5 Remember me\n");CHECK(legacy);
    auto renamed=parse(header+"section \"A\"\n| <C> +0.5 Remember me\n");CHECK(renamed);
    CHECK(serialize(legacy.song)==serialize(renamed.song));
    CHECK(serialize(legacy.song).find("fretmenot 1\n")==0);

    auto vheader=header;vheader.replace(10,1,"2");
    auto vbody=std::string("section \"V\"\n| <Am> [I](C3 @2) s[ee](C3) n[o](B2 @3)th[i](A2)ng in y[ou](C3 @4)r\n| <Am> [e](A2 @1)yes\n");
    auto vocal=parse(vheader+vbody);CHECK(vocal);
    auto& vb=vocal.song.sections[0].bars[0];CHECK(vb.vocal.text=="I see nothing in your");CHECK(vb.vocal.anchors.size()==5);
    CHECK(vb.vocal.anchors[0].offset==Rational(1));CHECK(vb.vocal.anchors[1].offset==Rational(3,2));
    CHECK(vb.vocal.anchors[2].offset==Rational(2));CHECK(vb.vocal.anchors[3].offset==Rational(5,2));CHECK(vb.vocal.anchors[4].offset==Rational(3));
    CHECK(vb.events.size()==1 && vb.events[0].kind==Kind::Chord);
    auto vsaved=serialize(vocal.song);auto vround=parse(vsaved);CHECK(vround);CHECK(serialize(vround.song)==vsaved);
    CHECK(vround.song.sections[0].bars[0].vocal.text==vb.vocal.text);
    for(size_t i=0;i<vb.vocal.anchors.size();++i) {
        auto& a=vb.vocal.anchors[i];auto& z=vround.song.sections[0].bars[0].vocal.anchors[i];
        CHECK(a.byte==z.byte && a.count==z.count && a.pitch==z.pitch && a.offset==z.offset && a.duration==z.duration);
    }
    auto relative=parse(vheader+"section \"V\"\n| [a](C3 @2) b[e](D3) c[i](E3 +1) @4 <F> d[o](F3)\n");CHECK(relative);
    CHECK(relative.song.sections[0].bars[0].vocal.anchors[1].offset==Rational(3,2));
    CHECK(relative.song.sections[0].bars[0].vocal.anchors[2].offset==Rational(2));
    CHECK(relative.song.sections[0].bars[0].events[0].offset==Rational(3));
    CHECK(parse(serialize(relative.song)));CHECK(parse(serialize(relative.song)).song.sections[0].bars[0].vocal.text==relative.song.sections[0].bars[0].vocal.text);
    auto tied=parse(vheader+"section \"V\"\n| @4 m[e](A3 dur=1)\n| [](A3 @1 dur=1 tie) [](B3 @2 dur=0.5)\n");CHECK(tied);
    CHECK(parse(serialize(tied.song)));CHECK(parse(serialize(tied.song)).song.sections[0].bars[1].vocal.anchors[0].tie);
    auto triplet=parse(vheader+"section \"V\"\n| [a](C3 @1 dur=1/3) [e](D3 +1/3 dur=1/3) [i](E3 +1/3 dur=1/3)\n");CHECK(triplet);
    auto compound=parse(vheader+"section \"V\"\n| {time=6/8} [a](C3 @1 dur=1/8n) [e](D3 +1/8n)\n");CHECK(compound);
    CHECK(compound.song.sections[0].bars[0].vocal.anchors[0].duration==Rational(1));
    CHECK(compound.song.sections[0].bars[0].vocal.anchors[1].offset==Rational(1));
    auto unpinned=parse(vheader+"section \"V\"\n| [a](C3) [e](D3) [i](E3) [o](F3)\n");CHECK(unpinned);
    for(int i=0;i<4;++i)CHECK(unpinned.song.sections[0].bars[0].vocal.anchors[i].offset==Rational(i));
    auto vocalEscaped=parse(vheader+"section \"V\"\n| \\[literal\\] [é](C#4 @2) \\| \\@\n");CHECK(vocalEscaped);CHECK(parse(serialize(vocalEscaped.song)));
    auto trailingContinue=parse(vheader+"section \"V\"\n| h[i](C3 @1 dur=1) [](D3 @2)\n");CHECK(trailingContinue);
    CHECK(parse(serialize(trailingContinue.song)));CHECK(serialize(parse(serialize(trailingContinue.song)).song)==serialize(trailingContinue.song));
    auto multiVocal=parse(vheader+"section \"V\"\n| [a](C3 @1) | [e](D3 @2)\n");CHECK(multiVocal);CHECK(multiVocal.song.sections[0].bars.size()==2);
    auto tabsVocal=parse(vheader+"section \"V\"\n| <C> {tab 1 0 1} {note \"Soft [tone]\"} [a](C3 @2)\n");CHECK(tabsVocal);CHECK(parse(serialize(tabsVocal.song)));
    auto gapTie=parse(vheader+"section \"V\"\n| [a](C3 @4 dur=1)\n|\n| [](C3 @1 dur=1 tie)\n");CHECK(!gapTie);
    auto plainBrackets=parse(vheader+"section \"V\"\n| \\[literal\\]\n");CHECK(plainBrackets);CHECK(plainBrackets.song.sections[0].bars[0].events[0].text=="[literal]");
    for(auto bad:{"[a](H3)","[a](C)","[a](C10)","[a](C3 @0)","[a](C3 @5)","[a](C3 @3) [e](D3 @2)","[a](C3 @2 @3)","[a](C3 dur=0)","[a](C3 dur=5)","[a](C3 dur=2) [e](D3 @2)","[a](C3 @2) [e](D3 @2)","[a](C3 dur=1 dur=1)","[a](C3 wat=1)","[a](C3", "[a]", "[](C3)","[a b](C3)","[a](C3 tie)","[a](C3 dur=1) [](D3 @2 tie)"}) {
        auto r=parse(vheader+"section \"V\"\n| "+bad+"\n","vocal.song");CHECK(!r);CHECK(r.errors[0].source=="vocal.song");CHECK(r.errors[0].line==9);
    }
    auto vr=expand(vocal.song);auto vl=songLayout(vocal.song,vr,0,480,800,1,Lyrics::Timeline);
    auto vc=render(vocal.song,vr,vl,0,false,Lyrics::Timeline,1);
    auto changedPitch=vocal.song;for(auto& bar:changedPitch.sections[0].bars)for(auto& a:bar.vocal.anchors)a.pitch="F#5";
    CHECK(vc.hash()==render(changedPitch,vr,vl,0,false,Lyrics::Timeline,1).hash());
    auto moved=vocal.song;moved.sections[0].bars[0].vocal.anchors[0].offset=Rational(1,2);
    CHECK(vc.hash()!=render(moved,vr,vl,0,false,Lyrics::Timeline,1).hash());
    CHECK(vl.cells[0].bounds.h<200);
    auto vowelOnly=parse(vheader+"section \"V\"\n| [a](C3 @2)\n");CHECK(vowelOnly);
    auto consonants=parse(vheader+"section \"V\"\n| br[a](C3 @2)\n");CHECK(consonants);
    auto anchorRefs=expand(vowelOnly.song);auto anchorLayout=songLayout(vowelOnly.song,anchorRefs,0,480,800,1,Lyrics::Timeline);
    auto vowelFrame=render(vowelOnly.song,anchorRefs,anchorLayout,0,false,Lyrics::Timeline,1);
    auto prefixFrame=render(consonants.song,anchorRefs,anchorLayout,0,false,Lyrics::Timeline,1);
    auto cell=anchorLayout.cells[0].bounds;int anchorX=cell.x+9+(cell.w-18)/4;
    bool vowelInk=false;
    for(int y=cell.y+40;y<cell.y+64;++y)for(int x=anchorX;x<anchorX+textWidth("a",2);++x) {
        CHECK(vowelFrame.pixel(x,y)==prefixFrame.pixel(x,y));vowelInk=vowelInk || vowelFrame.pixel(x,y);
    }
    CHECK(vowelInk);

    auto invalid=[&](std::string body){auto r=parse(header+body,"bad.song");CHECK(!r);CHECK(r.errors[0].source=="bad.song");CHECK(r.errors[0].line>0);};
    invalid("section \"A\"\nbar\nchord 5 \"C\"\n");invalid("section \"A\"\nbar\nchord 1/0 \"C\"\n");
    invalid("section \"A\"\nbar\nchord 1 \"C\" extra\n");invalid("section \"A\"\nbar\nchord 1 \"C\n");
    invalid("section \"A\"\nbar\nchord 1 \"C\"\nchord 1 \"G\"\n");invalid("section \"A\"\nbar time=4/3\n");
    invalid("section \"A\"\nbar tempo=0\n");invalid("section \"A\"\nbar length=5\n");invalid("section \"A\"\nbar length=0\n");
    invalid("section \"A\"\nbar\ntab 1 7 0 1\n");invalid("section \"A\"\nbar\ntab 4 1 0 2\n");
    invalid("section \"A\"\nbar\nplay \"missing\" 1\n");invalid("section \"A\"\nbar\nplay \"A\" 0\n");
    invalid("section \"A\"\nbar\nsection \"A\"\nbar\n");invalid("section \"Empty\"\n");invalid("bar\n");
    invalid("section \"A\"\nbar\nchord 99999999999999999999 \"C\"\n");
    // Decimal input is exact and interoperates with fractional positions.
    auto decimal=parse(header+"section \"A\"\nbar length=3.5\nlyric 1.5 \"Enter here\"\nchord 2.25 \"G\"\ntab 3.125 1 0 0.375\n");
    CHECK(decimal);auto& db=decimal.song.sections[0].bars[0];
    CHECK(db.length==Rational(7,2));CHECK(db.events[0].offset==Rational(1,2));
    CHECK(db.events[1].offset==Rational(5,4));CHECK(db.events[2].duration==Rational(3,8));
    CHECK(parse(serialize(decimal.song)));CHECK(serialize(parse(serialize(decimal.song)).song)==serialize(decimal.song));
    for(auto pos:{"1.0","1.500","1.001","4.999"}) CHECK(parse(header+"section \"A\"\nbar\nlyric "+pos+" \"Enter\"\n"));
    for(auto pos:{".5","1.","1.2.3","1.5/2","1e0","-1.5","+1.5","0.5","5.0","1.0001","999999999999999999.5"})
        invalid(std::string("section \"A\"\nbar\nlyric ")+pos+" \"Enter\"\n");
    invalid("section \"A\"\nbar\nlyric 1.5 \"One\"\nlyric 3/2 \"Duplicate\"\n");
    invalid("section \"A\"\nbar length=0.5\nlyric 1.5 \"Outside\"\n");
    invalid("section \"A\"\nbar\ntab 4.5 1 0 0.501\n");
    auto compact=parse(header+"section \"A\"\n|<Bm> +0.5 Enter softly |<G> Next phrase @3 <A> finish\n");CHECK(compact);
    auto expanded=parse(header+"section \"A\"\nbar\nchord 1 \"Bm\"\nlyric 1.5 \"Enter softly\"\nbar\nchord 1 \"G\"\nlyric 1 \"Next phrase\"\nchord 3 \"A\"\nlyric 3 \"finish\"\n");CHECK(expanded);
    CHECK(serialize(compact.song)==serialize(expanded.song));
    CHECK(compact.song.sections[0].bars.size()==2);
    CHECK(compact.song.sections[0].bars[0].events[1].offset==Rational(1,2));
    CHECK(serialize(compact.song).find("| <Bm> +0.5 Enter softly")!=std::string::npos);
    auto noteTime=parse(header+"section \"A\"\n| +1/8n <C>\n| {time=6/8 tempo=90} +1/8n <G>\n| +1/8n <Am>\nsection \"B\"\n| +1/8n <C>\n");CHECK(noteTime);
    CHECK(noteTime.song.sections[0].bars[0].events[0].offset==Rational(1,2));
    CHECK(noteTime.song.sections[0].bars[1].events[0].offset==Rational(1));
    CHECK(noteTime.song.sections[0].bars[2].events[0].offset==Rational(1));
    CHECK(noteTime.song.sections[1].bars[0].events[0].offset==Rational(1,2));
    auto annotations=parse(header+"section \"A\"\n| {length=1} <C> {note \"Pickup } // keep\"} {tab 1 3 0.5} +0.5 {tab 2 2 0.5}\n| {lyric \" padded \"} // comment\n|\n");CHECK(annotations);
    CHECK(annotations.song.sections[0].bars.size()==3);CHECK(annotations.song.sections[0].bars[2].events.empty());
    CHECK(serialize(parse(serialize(annotations.song)).song)==serialize(annotations.song));
    auto punctuation=parse(header+R"(section "A"
| <F#> Don't say "stop", sing C++ \| \<hello\> \@home \{now\} \\path \/\/ lyrics
)");
    // Unescaped + is deliberately a cursor marker, even inside prose.
    CHECK(!punctuation);
    auto literals=parse(header+R"(section "A"
| <F#> Don't say "stop", sing C\+\+ \| \<hello\> \@home \{now\} \\path \/\/ lyrics
)");CHECK(literals);
    CHECK(literals.song.sections[0].bars[0].events[1].text=="Don't say \"stop\", sing C++ | <hello> @home {now} \\path // lyrics");
    CHECK(serialize(parse(serialize(literals.song)).song)==serialize(literals.song));
    auto fine=parse(header+"section \"A\"\nbar\nlyric 998/997 \"First\"\nlyric 993/991 \"Second\"\n");CHECK(fine);
    CHECK(parse(serialize(fine.song)));CHECK(serialize(parse(serialize(fine.song)).song)==serialize(fine.song));
    for(auto body:{"| +4 <C>","| @0 text","| @3 text @2 more","| +0.5 +4", "| +1/0 text", "| @1/8n text", "| <C", "| {note \"oops\"", "| {unknown x}","| {tempo=0}","| <C> <G>","| one +0 two", "| dangling\\", "| {length=1} +1 text", "| {tab 1 0 5}", "| <C> }"})
        invalid("section \"A\"\n"+std::string(body)+"\n");
    auto mapped=parse(header+"section \"A\"\n|<C> hi |<G> there\n| @5 outside\n","inline.song");CHECK(!mapped);CHECK(mapped.errors[0].line==10);
    auto cursorEnd=parse(header+"section \"A\"\n| <C> +4 | <G>\n");CHECK(cursorEnd);
    auto mixed=parse(header+"section \"A\"\nbar time=6/8\nchord 1 \"C\"\n| +1/8n <G>\n");CHECK(mixed);CHECK(mixed.song.sections[0].bars[1].events[0].offset==Rational(1));
    // In the default layout, a half-beat delay shifts the visible lyric by 1/8 bar.
    auto onset=parse(header+"section \"A\"\nbar\nlyric 1 \"Enter\"\n");CHECK(onset);
    RecordingDisplay lyricDisplay;Application lyricApp(onset.song,lyricDisplay);
    CHECK(lyricApp.lyrics==Lyrics::Timeline);
    for(int columns=2;columns<=4;++columns) {
        auto refs=expand(onset.song);auto grid=layout(1,0,800,480,columns);
        auto early=render(onset.song,refs,grid,0,false,lyricApp.lyrics,1);
        auto lateSong=onset.song;lateSong.sections[0].bars[0].events[0].offset=Rational(1,2);
        auto late=render(lateSong,refs,grid,0,false,lyricApp.lyrics,1);
        auto rect=grid.cells[0].bounds;int dx=(rect.w-18)/8;bool ink=false;
        for(int y=rect.y+86;y<rect.y+100;++y)for(int x=rect.x+9;x<rect.x+69;++x) {
            CHECK(early.pixel(x,y)==late.pixel(x+dx,y));ink=ink||early.pixel(x,y);
        }
        CHECK(ink);CHECK(early.hash()!=late.hash());
        for(int y=rect.y+86;y<rect.y+100;++y)for(int x=rect.x+9;x<rect.x+9+dx;++x) CHECK(!late.pixel(x,y));
    }
    auto changes=parse(header+"section \"A\"\nbar\nbar time=3/4 tempo=90\nbar\nbar time=6/8 tempo=120\nsection \"B\"\nbar\n");CHECK(changes);
    auto& bars=changes.song.sections[0].bars;CHECK(seconds(bars[0])==2);CHECK(seconds(bars[1])==2);CHECK(seconds(bars[2])==2);CHECK(seconds(bars[3])==1.5);CHECK(quarterLength(bars[3])==Rational(3));CHECK(changes.song.sections[1].bars[0].bpm==120);
    CHECK(!good.song.capo);
    CHECK(serialize(good.song).find("capo ")==std::string::npos);
    for(int fret:{0,2,12,24}) {
        auto capo=parse(header+"capo "+std::to_string(fret)+"\nsection \"A\"\nbar\n");
        CHECK(capo);CHECK(capo.song.capo && *capo.song.capo==fret);
        auto roundtrip=parse(serialize(capo.song));CHECK(roundtrip);CHECK(roundtrip.song.capo==capo.song.capo);
    }
    for(auto value:{"-1","25","2.5","1/2","two","\"2\"","","2 extra"})
        invalid(std::string("capo ")+value+"\nsection \"A\"\nbar\n");
    invalid("capo 2\ncapo 3\nsection \"A\"\nbar\n");
    invalid("section \"A\"\nbar\ncapo 2\n");
    auto& s=good.song;RecordingDisplay d;Application a(s,d,800,480);a.draw();CHECK(d.full==1);a.action(Action::Toggle);a.tick(1.99);CHECK(a.current==0);a.tick(.01);CHECK(a.current==1);a.tick(.5);CHECK(a.current==2);CHECK(a.elapsed<1e-8);
    a.action(Action::Toggle);a.tick(100);CHECK(a.current==2);a.action(Action::PreviousSection);CHECK(a.current==0);a.action(Action::NextSection);CHECK(a.current==2);
    a.action(Action::Restart);CHECK(a.current==0);a.action(Action::Faster);a.action(Action::Toggle);a.tick(2/a.rate);CHECK(a.current==1);
    a.tick(100);CHECK(!a.playing);CHECK(a.current==3);a.action(Action::Toggle);CHECK(a.current==0);CHECK(a.playing);
    a.action(Action::Power);CHECK(a.sleeping);CHECK(!a.playing);a.action(Action::Next);CHECK(a.current==0);a.action(Action::Power);CHECK(!a.sleeping);
    for(int n=2;n<=4;++n){auto l=layout(19,18,800,480,n);CHECK(l.pages==size_t((19+2*n-1)/(2*n)));CHECK(l.cells.back().index==18);for(auto& cell:l.cells){CHECK(cell.bounds.x>=0);CHECK(cell.bounds.y+cell.bounds.h<438);CHECK(cell.bounds.x+cell.bounds.w<=800);}}
    auto l=layout(4,0,800,480,2);CHECK(l.cells.size()==4);CHECK(layout(4,0,800,100,2).cells.empty());CHECK(layout(4,0,800,480,0).cells.empty());
    auto frame=render(s,a.timeline,l,0,false,Lyrics::Below,1);CHECK(frame.bits.size()==48000);CHECK(frame.pixel(21,85));CHECK(!frame.pixel(401,85));
    CHECK(frame.hash()==render(s,a.timeline,l,0,false,Lyrics::Below,1).hash());CHECK(frame.hash()!=render(s,a.timeline,l,1,false,Lyrics::Below,1).hash());
    auto capoSong=s;capoSong.capo=2;
    auto capoFrame=render(capoSong,a.timeline,l,0,false,Lyrics::Below,1);
    CHECK(capoFrame.pixel(684,22));CHECK(!frame.pixel(684,22));
    // Metadata must not alter musical content or the area below the header.
    for(int y=44;y<480;++y)for(int x=0;x<800;++x) {
        if(frame.pixel(x,y)!=capoFrame.pixel(x,y)){CHECK(false);}
    }
    capoSong.capo=0;auto noCapoFrame=render(capoSong,a.timeline,l,0,false,Lyrics::Below,1);
    CHECK(!noCapoFrame.pixel(684,22));CHECK(noCapoFrame.hash()!=frame.hash());
    capoSong.capo=24;capoSong.title=std::string(100,'W');
    auto longTitle=render(capoSong,a.timeline,l,0,true,Lyrics::Below,1);
    capoSong.title="Short";auto shortTitle=render(capoSong,a.timeline,l,0,true,Lyrics::Below,1);
    for(int y=0;y<44;++y)for(int x=670;x<800;++x) {
        if(longTitle.pixel(x,y)!=shortTitle.pixel(x,y)){CHECK(false);}
    }
    CHECK(seconds(capoSong.sections[0].bars[0])==seconds(s.sections[0].bars[0]));
    a.touch(400,460);CHECK(a.playing);a.touch(550,460);CHECK(a.current==1);
    RecordingDisplay pages;Application paged(lib.entries[lib.search("Amber")[0]].song,pages,800,480);paged.perRow=2;paged.draw();paged.seek(4);CHECK(pages.full==2);paged.seek(5);CHECK(pages.partial==1);
    EInk ink(800,480);Canvas black;black.fill({0,0,800,480},true);ink.request(black,Refresh::Full);CHECK(ink.busy());ink.tick(.4);CHECK(ink.fullCount==0);ink.tick(.4);CHECK(ink.fullCount==1);CHECK(ink.optical[0]==0);
    Canvas white;ink.request(white,Refresh::Partial);ink.tick(.16);CHECK(ink.partialCount==1);CHECK(ink.optical[0]>0 && ink.optical[0]<255);
    ink.request(white,Refresh::Full);ink.tick(.8);CHECK(ink.optical[0]==255);
    ink.request(black,Refresh::Partial);ink.request(black,Refresh::Full);ink.request(white,Refresh::Partial);ink.tick(10);CHECK(ink.fullCount==3);CHECK(ink.committed.hash()==white.hash());
    // Content-sized portrait rows and matching touch/optical coordinates.
    RecordingDisplay portraitDisplay;Application portrait(lib.entries[lib.search("Amber")[0]].song,portraitDisplay);
    CHECK(portrait.width==480 && portrait.height==800 && portrait.perRow==1);
    portrait.draw();CHECK(portraitDisplay.last.width==480 && portraitDisplay.last.height==800);
    auto& portraitSong=lib.entries[lib.search("Amber")[0]].song;
    auto portraitGrid=songLayout(portraitSong,portrait.timeline,0,480,800,1,Lyrics::Timeline);
    CHECK(portraitGrid.cells.size()==9);CHECK(portraitGrid.pages==2);
    CHECK(portraitGrid.cells[0].bounds.w==440);
    CHECK(portraitGrid.cells.back().bounds.y+portraitGrid.cells.back().bounds.h<758);
    portrait.touch(250,portraitGrid.cells.back().bounds.y+10);CHECK(portrait.current==8);
    portrait.touch(320,775);CHECK(portrait.current==9);CHECK(portraitDisplay.full==2);
    portrait.touch(35,775);CHECK(portrait.current==8);
    portrait.touch(130,775);CHECK(portrait.current==0);
    portrait.touch(240,775);CHECK(portrait.playing);
    portrait.action(Action::Power);CHECK(portraitDisplay.last.width==480 && portraitDisplay.last.height==800);
    EInk portraitInk;Canvas portraitBlack(480,800);portraitBlack.pixel(479,799,true);
    portraitInk.request(portraitBlack,Refresh::Full);portraitInk.tick(1);
    CHECK(portraitInk.committed.pixel(479,799));CHECK(portraitInk.optical.back()==0);
    portraitInk.request(Canvas(800,480),Refresh::Full);CHECK(!portraitInk.busy());
    auto compactRows=parse(header+"section \"A\"\n| <C>\n| <C> Short line\n| <C> A deliberately long lyric phrase that needs several readable lines rather than being squeezed into tiny letters\n| {tab 1 3 1} Words under the staff\n| {note \"Note\"}\n");CHECK(compactRows);
    auto rowRefs=expand(compactRows.song);auto rows=songLayout(compactRows.song,rowRefs,0,480,800,1,Lyrics::Timeline);
    CHECK(rows.cells.size()==5);CHECK(rows.cells[0].bounds.h==32);CHECK(rows.cells[1].bounds.h==64);
    CHECK(rows.cells[2].bounds.h>rows.cells[1].bounds.h);CHECK(rows.cells[3].bounds.h>=104);
    for(size_t i=1;i<rows.cells.size();++i)CHECK(rows.cells[i].bounds.y==rows.cells[i-1].bounds.y+rows.cells[i-1].bounds.h+8);
    size_t nextBar=0;
    while(nextBar<portrait.timeline.size()) {
        auto page=songLayout(portraitSong,portrait.timeline,nextBar,480,800,1,Lyrics::Timeline);
        CHECK(!page.cells.empty());CHECK(page.cells.front().index==nextBar);
        for(auto& cell:page.cells){CHECK(cell.index==nextBar++);CHECK(cell.bounds.y+cell.bounds.h<=752);}
    }
    auto lateRows=compactRows.song;lateRows.sections[0].bars[1].events.back().offset=Rational(7,2);
    auto lateGrid=songLayout(lateRows,rowRefs,0,480,800,1,Lyrics::Timeline);
    CHECK(lateGrid.cells[1].bounds.h>rows.cells[1].bounds.h);
    // Source line reporting, comments, escape handling, ASCII syntax strictness.
    auto bad=parse(header+"section \"A\"\nbar\nlyric 0 \"oops\"\n","line.song");CHECK(bad.errors.front().line==10);
    auto escaped=parse(header+"# comment\nsection \"A\"\nbar # normal\nlyric 1 \"Say \\\"hi\\\"\" # annotation\n");CHECK(escaped);CHECK(parse(serialize(escaped.song)));
    // Adversarial parser smoke: bounded, deterministic byte mutations must never crash.
    auto seed=serialize(good.song);for(size_t i=0;i<seed.size();++i){auto mutation=seed;mutation[i]=char((i*31)%127);parse(mutation);}
    for(size_t i=0;i<vsaved.size();++i){auto mutation=vsaved;mutation[i]=char((i*31)%127);auto p=parse(mutation);if(p){auto saved=serialize(p.song);CHECK(parse(saved));}}
    std::cout<<checks<<" checks passed; 16 songs validated; parser mutation smoke passed.\n";
}
