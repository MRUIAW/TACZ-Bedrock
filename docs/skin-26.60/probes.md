# 类型化编译/链接探针（只作证据，不执行）

从下列 C++ 代码块提取为独立 TU。各 TU 先加入公共包含；没有 hook、地址转换或运行入口。DLL 只链接，不加载。

## common

```cpp
#include "mc/client/components/ClientSkin.h"
#include "mc/client/components/ClientSkinSystem.h"
#include "mc/client/model/Geometry.h"
#include "mc/client/model/GeometryGroup.h"
#include "mc/client/model/GeometryInfo.h"
#include "mc/client/model/GeometryPtr.h"
#include "mc/client/network/PersonaNetworkHandlerDelegate.h"
#include "mc/client/network/SkinProcessingRequest.h"
#include "mc/client/persona/Skin.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/renderer/FrameUpdateContext.h"
#include "mc/client/renderer/TextureGroup.h"
#include "mc/client/renderer/actor/ActorRenderData.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/minecraft_renderer/resources/ClientTexture.h"
#include "mc/world/actor/player/SerializedSkinImpl.h"
#include "mc/world/actor/player/AnimatedImageData.h"
#include "mc/world/actor/player/SerializedPersonaPieceHandle.h"
#include <type_traits>
#define PROBE extern "C" __declspec(dllexport)
```

## api

```cpp
PROBE void frame(FrameUpdateContext& f, IClientInstance& c) { ClientSkinSystem::frameUpdate(f,c); }
PROBE void create(IClientInstance& c, AnimationComponent& a, SerializedSkinRef const& s) { ClientSkinSystem::createOrUpdate(c,a,s,nullptr,nullptr,false,{}); }
PROBE void apply(IClientInstance& c, Player& p, SerializedSkinRef const& s) { ClientSkinSystem::applySkinToPlayer(c,p,s); }
PROBE bool ready(IClientInstance& c, std::string_view n) { return ClientSkinSystem::isAnySkinOfNameInitialized(c,n); }
PROBE void lifecycle(IClientInstance& c, std::string const& n) { ClientSkinSystem::tick(c); ClientSkinSystem::reload(c); ClientSkinSystem::remove(c,n); ClientSkinSystem::shutdown(c); }
PROBE void update(ClientSkinInfoData& i, SerializedSkinRef const& s) { i.$updateSkin(s,nullptr,nullptr); }
PROBE bool valid(ClientSkinInfoData& i) { return i.$hasValidTexture(); }
PROBE bool ref_valid(SerializedSkinRef const& s) { return s.isValid(); }
PROBE void clone_ref(SerializedSkinRef& a, SerializedSkinRef const& b) { a=b; }
PROBE void release_ref(SerializedSkinRef* s) { s->~SerializedSkinRef(); }
PROBE bool image_empty(mce::Image const& i) { return i.isEmpty(); }
PROBE mce::ClientTexture handle_copy(mce::ClientTexture const& h) { return h; }
PROBE mce::TexturePtr texture(BedrockTexture const& b, ResourceLocation const& r, cg::TextureSetLayerType l) { return mce::TexturePtr(b,r,l); }
PROBE void release_texture(mce::TexturePtr* p) { p->~TexturePtr(); }
PROBE BedrockTexture& upload(mce::TextureGroup& g, ResourceLocation const& r, cg::ImageBuffer b) { return g.uploadTexture(r,std::move(b)); }
```

## virtual

```cpp
PROBE LocalPlayer* local(IClientInstance& c) { return c.getLocalPlayer(); }
PROBE auto subclient(IClientInstance& c) { return c.getClientSubId(); }
PROBE auto textures(IClientInstance& c) { return c.getTextureGroup(); }
PROBE auto geometries(IClientInstance& c) { return c.getGeometryGroup(); }
PROBE PersonaAppearance const* remote(IPersonaNetworkHandlerDelegate const& d, mce::UUID const& id) { return d.tryGetRemoteAppearance(id); }
```

## fields

```cpp
static_assert(sizeof(ClientSkin)==384);
static_assert(sizeof(ClientSkinInfoData)==328);
static_assert(sizeof(mce::Image)==48);
static_assert(sizeof(mce::ClientTexture)==16);
static_assert(!std::is_empty_v<GeometryPtr> && !std::is_empty_v<GeometryInfo>);
static_assert(std::is_empty_v<FrameUpdateContextBase>);
PROBE auto skin_owner(Player const& p) { return p.mSkin.get()->mSkinImpl.get(); }
PROBE int guarded_fields(SerializedSkinImpl const& s) { return int(s.mArmSizeType) + int(s.mIsPersona) + int(s.mPersonaPieces->size()) + int(s.mSkinAnimatedImages->size()) + int(s.mFullId->size()) + int(s.mDefaultGeometryName->size()); }
PROBE auto cpu_image(SerializedSkinImpl const& s) { return &s.mSkinImage.get().mImageBytes; }
PROBE auto texture_data(ClientSkin const& s) { return s.mSkinInfoData->mSkinTexture->mBedrockTextureData.get(); }
PROBE auto geometry_info(GeometryPtr const& p) { return p.mGeometryInfoPtr.get(); }
PROBE auto geometry(GeometryInfo const& i) { return i.mPtr.get(); }
PROBE auto actor(ActorRenderData const& d) { return d.mActor; }
PROBE auto request(SkinProcessingRequest const& r) { return r.mRequestId; }
PROBE auto appearance_arm(PersonaAppearance const& a) { return a.mCustomSkinArmSize; }
PROBE auto thread_marker(SerializedSkinRef const& s) { return s.mSkinImpl.get()->mThreadIdInitialized; }
```

## missing

```cpp
PROBE void request_apply(PersonaNetworkHandlerDelegate& d,IClientInstance& c,SkinProcessingRequest const& r,SerializedSkinRef const& s) { d._applyPlayerSkin(c,r,s,nullptr,nullptr); }
PROBE void request_cancel(PersonaNetworkHandlerDelegate& d,mce::UUID const& id) { d._removeOldSkinProcessRequests(id); }
PROBE PersonaAppearance const* request_remote(PersonaNetworkHandlerDelegate const& d,mce::UUID const& id) { return d.$tryGetRemoteAppearance(id); }
PROBE Geometry::Node const* request_node(Geometry const& g,std::string_view n) { return g.getNode(n); }
PROBE mce::Image const* request_image(Skin const& s,Bedrock::NotNullNonOwnerPtr<MinecraftGraphics> const& g) { return s.getSkinImage(g); }
```
