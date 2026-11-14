#include <doctest/doctest.h>
#include "pack/NativeTooltip.h"
#include <limits>
using namespace tacz::pack;

TEST_CASE("Native tooltip eligibility only includes known TACZ item categories") {
    for (auto kind:{ItemKind::Gun,ItemKind::Attachment,ItemKind::Ammo}) CHECK(nativeTooltipKind(kind));
    CHECK_FALSE(nativeTooltipKind(static_cast<ItemKind>(99)));
    AttachmentTooltipVariants gun{"gun","gun"},ammo{"ammo","ammo"},attachment{"shift hint","support list"};
    for (auto const* variants:{&gun,&ammo,&attachment}) for (bool shift:{false,true})
        CHECK(variants->select(shift)==(shift ? variants->expanded : variants->collapsed));
}
TEST_CASE("Native tooltip storage checks reject impossible sizes and bounded oversized buffers") {
    struct Row { size_t size,capacity,formatted,formattedCapacity; bool valid; };
    for (auto row:{Row{0,15,0,15,true},Row{100,100,100,200,true},
        Row{NativeTooltipByteLimit,NativeTooltipByteLimit,1,15,true},
        Row{16,15,0,15,false},Row{0,15,16,15,false},
        Row{NativeTooltipByteLimit+1,NativeTooltipByteLimit+1,0,15,false},
        Row{0,15,NativeTooltipByteLimit+1,NativeTooltipByteLimit+1,false},
        Row{1,NativeTooltipByteLimit*4+1,0,15,false},Row{0,15,1,NativeTooltipByteLimit*4+1,false}})
        CHECK(nativeTooltipStorageValid(row.size,row.capacity,row.formatted,row.formattedCapacity)==row.valid);
}
TEST_CASE("Native tooltip adoption requires complete selected text and finite positive box") {
    struct Row { std::string expected,content,formatted; float width,height; bool valid; };
    for (auto const& row:{Row{"§f配件\n§7支持：\nAKM","§f配件\n§7支持：\nAKM","§f配件\n§7支持：\nA\nKM",120,30,true},
        Row{"hint","list","hint",120,30,false},Row{"hint","hint","other",120,30,false},
        Row{"title\nlist","title\nlist","title",120,30,false},Row{"hint","hint","",120,30,false},
        Row{"","","",120,30,false},Row{"hint","hint","hint",0,30,false},
        Row{"hint","hint","hint",120,-1,false},Row{"hint","hint","hint",16385,30,false},
        Row{"hint","hint","hint",120,std::numeric_limits<float>::infinity(),false},
        Row{"hint","hint","hint",std::numeric_limits<float>::quiet_NaN(),30,false}})
        CHECK(nativeTooltipLayoutAdopted(row.expected,row.content,row.formatted,row.width,row.height)==row.valid);
    CHECK(nativeTooltipTextKey("§r§7……另有 3 把支持枪械\n")=="……另有3把支持枪械");
}
TEST_CASE("Native tooltip fallback reasons are sticky until explicit retry") {
    for (auto reason:{TooltipFallback::HookUnavailable,TooltipFallback::LayoutInvalid,
        TooltipFallback::OriginException,TooltipFallback::NotAdopted}) {
        NativeTooltipState state; state.reset(true);
        CHECK(state.nativeAllowed(true)); CHECK_FALSE(state.nativeAllowed(false));
        state.fail(reason); state.fail(TooltipFallback::NotAdopted); state.observe(1,true,true);
        CHECK(state.fallback==reason); CHECK_FALSE(state.adopted); CHECK_FALSE(state.nativeAllowed(true));
        CHECK(tooltipFallbackName(reason)!="none");
        state.reset(true); CHECK(state.nativeAllowed(true)); CHECK(state.pendingFrames==0);
    }
    NativeTooltipState unavailable; unavailable.reset(false);
    CHECK(unavailable.fallback==TooltipFallback::HookUnavailable);
}
TEST_CASE("Native tooltip times out after distinct render frames without accepting a partial proof") {
    for (auto proof:{std::pair{false,false},std::pair{true,false},std::pair{false,true}}) {
        NativeTooltipState state; state.reset(true);
        for (uint64_t frame=0;frame<NativeTooltipFrameLimit;++frame) {
            state.observe(frame,proof.first,proof.second);
            state.observe(frame,proof.first,proof.second); // multi-pass is one frame
            CHECK(state.pendingFrames==frame+1);
            CHECK(state.nativeAllowed(true)==(frame+1<NativeTooltipFrameLimit));
        }
        CHECK(state.fallback==TooltipFallback::NotAdopted);
    }
}
TEST_CASE("Native tooltip adoption resets grace and a later Shift mismatch starts a new budget") {
    NativeTooltipState state; state.reset(true);
    state.observe(10,false,false); state.observe(11,true,true);
    CHECK(state.adopted); CHECK(state.pendingFrames==0);
    for (uint64_t frame=12;frame<12+NativeTooltipFrameLimit-1;++frame) state.observe(frame,false,false);
    CHECK(state.nativeAllowed(true)); CHECK_FALSE(state.adopted);
    state.observe(30,true,true); CHECK(state.pendingFrames==0);
    state.reset(false); CHECK_FALSE(state.nativeAllowed(true));
    state.reset(true); CHECK(state.nativeAllowed(true));
}
