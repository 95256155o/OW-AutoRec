// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <string>
#include <cwctype>
#include <initializer_list>

namespace ow {
using std::wstring;
enum class Cue { none, start, vote, win, loss, draw, post, lobby, missing, skip };
inline const char *label(Cue c) {
    static const char *names[] = {"NONE","START","MAP","WIN","LOSS","DRAW","POST","LOBBY","NO_VIDEO","SKIP"};
    return names[int(c)];
}
inline bool result(Cue c) { return c==Cue::win || c==Cue::loss || c==Cue::draw; }
inline wstring compact(const wstring &s) {
    wstring out;
    for (auto ch:s) {
        if (ch>=L'a' && ch<=L'z') ch-=32;
        if ((ch>=L'A' && ch<=L'Z') || (ch>=0x3400 && ch<=0x9fff)) out+=ch;
    }
    return out;
}
inline bool has(const wstring &s,std::initializer_list<const wchar_t*> words) {
    for(auto x:words) if(s.find(x)!=wstring::npos) return true;
    return false;
}
// Only pass large text from the central banner, never the chat / kill feed.
inline Cue banner(const wstring &text) {
    auto s=compact(text);
    if(s.size()>13 || has(s,{L"ROUND",L"回合",L"CAPTURE",L"POINT",L"REPLAY"})) return Cue::none;
    if(has(s,{L"VICTORY",L"VICT0RY",L"VCTORY",L"VICTRY",L"胜利",L"勝利"})) return Cue::win;
    if(has(s,{L"DEFEAT",L"DEFEAI",L"战败",L"戰敗",L"失败",L"失敗"})) return Cue::loss;
    if(s==L"DRAW" || s==L"平局" || s==L"平手") return Cue::draw;
    return Cue::none;
}
inline Cue words(const wstring &text) {
    auto s=compact(text);
    if(has(s,{L"PLAYOFTHEGAME",L"MATCHCOMPLETE",L"MATCHSUMMARY",L"VICTORYPOSE",
              L"全场最佳",L"全場最佳",L"比赛总结",L"比赛结束",L"对战结束"})) return Cue::post;
    if(has(s,{L"VOTEFORAMAP",L"VOTEFORANEXTMAP",L"VOTEFORTHENEXTMAP",L"VOTEONAMAP",
        L"MAPVOTING",L"MAPVOTE",L"CHOOSEAMAP",L"SELECTAMAP",L"RANDOMMAP",L"VOTEYOURMAP",
        L"地图投票",L"投票选择地图",L"选择一张地图",L"随机地图",L"地圖投票",L"投票選擇地圖"}))
        return Cue::vote;
    if(has(s,{L"ASSEMBLEYOURTEAM",L"SELECTYOURHERO",L"CHOOSEYOURHERO",L"HEROBANS",
        L"SELECTHEROESTOBAN",L"SELECTYOURBANS",L"BANHEROES",L"PREFERREDHERO",
        L"PREPARETOATTACK",L"PREPAREYOURDEFENSES",L"PREPARETODEFEND",
        L"ATTACKCOMMENCESIN",L"ATTACKERSINCOMING",L"集结你的队伍",L"集结队伍",
        L"选择你的英雄",L"选择要禁用的英雄",L"英雄禁用",L"禁用英雄",L"准备进攻",L"准备防守",
        L"準備進攻",L"準備防守",L"集結你的隊伍"})) return Cue::start;
    if(has(s,{L"FINDINGGAME",L"WHILEYOUWAIT",L"SEARCHINGFORGAME",L"ENTERINGPRACTICERANGE",
        L"正在搜索比赛",L"正在寻找比赛",L"等待期间",L"正在搜寻比赛"}) ||
        (has(s,{L"HEROES",L"英雄"}) && has(s,{L"SHOP",L"商城"}) && has(s,{L"BATTLEPASS",L"战令",L"通行证"})))
        return Cue::lobby;
    return Cue::none;
}

enum class Action { idle, begin, end };
struct Match {
    // Monotonic milliseconds. An OBS start event must acknowledge each request.
    bool owned=false, pending=false, stopping=false, enabled=true;
    long long startAt=0, until=0, lastAt=-10000, due=0, missingAt=-1, lobbyAt=-1;
    int hits=0, tail=0, limit=3600000;
    Cue last=Cue::none, outcome=Cue::none;
    bool next=false;
    void clear(long long now,int cooldown=5000) {
        owned=pending=stopping=false;
        due=0; until=now+cooldown; last=Cue::none; hits=0;
        lobbyAt=missingAt=-1; outcome=Cue::none; next=false;
    }
    Action begin(long long now) {
        pending=true; startAt=now; hits=0; last=Cue::none;
        return Action::begin;
    }
    void started(long long now) {
        if(pending) {owned=true; pending=false; startAt=now;}
    }
    Action end() {
        if(!owned || stopping) return Action::idle;
        stopping=true; return Action::end;
    }
    Action tick(long long now) {
        if(pending && now-startAt>15000) clear(now,30000);
        if(!owned || stopping) return Action::idle;
        if((due && now>=due) || now-startAt>=limit ||
           (missingAt>=0 && now-missingAt>=90000) ||
           (lobbyAt>=0 && now-lobbyAt>=6000)) return end();
        return Action::idle;
    }
    Action seen(Cue c,long long now,bool busy) {
        if(stopping || pending || !enabled || (!owned && (busy || now<until))) {
            hits=0; last=Cue::none; return Action::idle;
        }
        if(c==Cue::skip) {missingAt=-1; return tick(now);}
        hits=(last==c && now-lastAt<=2700)?hits+1:1;
        last=c; lastAt=now;
        if(!owned) {
            if((c==Cue::vote || c==Cue::start) && hits>=2) return begin(now);
            return Action::idle;
        }
        if(c==Cue::missing) {if(missingAt<0) missingAt=now;} else missingAt=-1;
        if(c==Cue::lobby) {if(lobbyAt<0) lobbyAt=now;} else lobbyAt=-1;
        if(result(c) && now-startAt>=5000 && hits>=2 && !result(outcome)) {
            outcome=c; due=now+tail;
        }
        // Never treat the half-time hero picker or round results as match end.
        if(c==Cue::post && hits>=2 && !due) due=now+tail;
        if(c==Cue::vote && hits>=2 && (due || now-startAt>150000)) {
            next=true; return end();
        }
        return tick(now);
    }
};
} // namespace ow
