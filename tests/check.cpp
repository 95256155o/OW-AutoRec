// SPDX-License-Identifier: GPL-2.0-or-later
#include "vision.hpp"
#include <cassert>
#include <fstream>
#include <filesystem>
#include <io.h>
#include <fcntl.h>
using namespace ow;
int wmain(int argc,wchar_t **argv) {
    using A=Action; using C=Cue;
    Match m;
    assert(m.tail==0);
    m.tail=10000;
    auto see=[&](C c,int t){return m.seen(c,t,m.owned);};
    assert(words(L"Vote for a Map")==C::vote && words(L"准备进攻")==C::start);
    assert(banner(L"ROUND VICTORY")==C::none && banner(L"VICTORY!")==C::win);
    assert(banner(L"战败")==C::loss && banner(L"平局")==C::draw);
    assert(see(C::vote,1)==A::idle && see(C::none,500)==A::idle);
    assert(see(C::vote,1000)==A::idle && see(C::vote,1500)==A::begin);
    m.started(2000);
    assert(see(C::start,20000)==A::idle && see(C::start,20500)==A::idle);
    assert(see(C::loss,21000)==A::idle && see(C::none,21500)==A::idle);
    assert(see(C::win,22000)==A::idle && see(C::win,22500)==A::idle);
    assert(m.outcome==C::win && m.tick(32499)==A::idle && m.tick(32500)==A::end);
    assert(m.tick(33500)==A::idle);
    m.clear(34000);
    assert(m.seen(C::start,40000,true)==A::idle && m.seen(C::start,40500,true)==A::idle);
    assert(m.end()==A::idle);
    m.begin(41000); m.started(42000);
    see(C::missing,44000); see(C::none,64000); assert(m.tick(150000)==A::idle);
    see(C::missing,151000); assert(m.tick(241000)==A::end);
    m.clear(245000);m.begin(250000);m.started(251000);
    see(C::post,265000);see(C::skip,265500);see(C::post,266500);
    assert(m.tick(276500)==A::end && m.outcome==C::none);
    m.clear(280000);m.begin(281000);m.started(282000);
    see(C::vote,500000);assert(see(C::vote,501000)==A::end && m.next);
    m.clear(502000);m.begin(503000);assert(m.tick(520000)==A::idle && !m.pending);
    puts("Match state tests passed.");
    if(argc==1) return 0;
    winrt::init_apartment();
    Reader reader;
    if(wstring(argv[1])==L"--stream" || wstring(argv[1])==L"--shapes") {
        bool shapes=wstring(argv[1])==L"--shapes";
        _setmode(_fileno(stdin),_O_BINARY);
        Pixels p(W*H*4);
        Match replay;
        replay.begin(0);replay.started(0);
        int index=0;
        while(fread(p.data(),1,p.size(),stdin)==p.size()) {
            auto c=shapes?Banner::detect(p):reader.read(p,true);
            auto a=replay.seen(c,index*400LL,true);
            if((c!=C::skip && c!=C::none) || a==A::end) {
                printf("%d %s%s\n",index,label(c),a==A::end?" STOP":"");
                fflush(stdout);
            }
            index++;
        }
        printf("scanned %d\n",index);
        return 0;
    }
    reader.verbose=_wgetenv(L"OW_DEBUG")!=nullptr;
    for(int i=1;i<argc;i++) {
        Pixels p(W*H*4);
        std::ifstream f(std::filesystem::path(argv[i]),std::ios::binary);
        if(!f.read((char*)p.data(),p.size())) return 2;
        auto idle=reader.read(p,false);
        reader.sequence=2;
        auto active=reader.read(p,true);
        printf("%d idle=%s recording=%s\n",i,label(idle),label(active));
    }
}
