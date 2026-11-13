#pragma once
#include <cstdint>

namespace tacz::gun::crawlintent {
struct Checks {
    bool enabled=true, online=true, sameScope=true, alive=true, spectator=false;
    bool riding=false, swimming=false, grounded=true, sleeping=false, gliding=false, jumping=false;
    bool gunAllowed=true;
    char const* reason() const {
        if (!enabled) return "disabled";
        if (!online) return "offline";
        if (!sameScope) return "scope-changed";
        if (!alive) return "dead";
        if (spectator) return "spectator";
        if (riding) return "riding";
        if (swimming) return "swimming";
        if (!grounded) return "airborne";
        if (sleeping) return "sleeping";
        if (gliding) return "gliding";
        if (jumping) return "jumping";
        if (!gunAllowed) return "gun-policy";
        return "none";
    }
    bool allowed() const { return reason()[0]=='n'; }
};
enum class Write { None, Set, Clear };
struct Input {
    bool hold=false,desired=false,down=false,hasEnter=false;
    uint64_t lastEnter=0;
    void clear() { desired=down=false; }
    bool key(bool pressed,bool eligible,uint64_t tick) {
        bool previous=desired,edge=pressed&&!down;
        down=pressed;
        if (!eligible) desired=false;
        else if (hold ? pressed : edge) {
            bool next=hold ? pressed : !desired;
            if (!next) desired=false;
            else if (!desired && (!hasEnter || (tick>=lastEnter && tick-lastEnter>=10))) {
                desired=true; hasEnter=true; lastEnter=tick;
            }
        } else if (hold && !pressed) desired=false;
        return previous!=desired;
    }
};
struct State {
    bool desired=false, ownedIntent=false, hasEnter=false;
    uint64_t sequence=0, lastEnter=0;
    char const* accept(bool value,uint64_t seq,uint64_t tick) {
        if (!seq || seq<=sequence) return "sequence";
        sequence=seq; // Consume rejected requests as well; a retry needs a fresh sequence.
        if (value && hasEnter && (tick<lastEnter || tick-lastEnter<10)) return "cooldown";
        desired=value;
        if (value) { hasEnter=true; lastEnter=tick; }
        return "none";
    }
    Write step(Checks const& checks,bool nativeCrawl,bool protectedNative) {
        if (!checks.allowed()) desired=false;
        if (!desired) {
            bool clear=ownedIntent && !protectedNative;
            ownedIntent=false;
            return clear ? Write::Clear : Write::None;
        }
        // Existing native crawl belongs to the engine. Only claim a false->true write.
        if (!ownedIntent && (nativeCrawl || protectedNative)) return Write::None;
        if (protectedNative) { ownedIntent=false; return Write::None; }
        ownedIntent=true;
        return Write::Set;
    }
};
} // namespace tacz::gun::crawlintent
