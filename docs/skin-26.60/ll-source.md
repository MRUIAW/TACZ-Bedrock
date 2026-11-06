# LeviLamina v26.60.3 源码证据

固定 tag，源码树 SHA：`61aecec283d0b3cc18e6ddf89ccd8f87ab4b56d3`；保留源路径用于 client/双端判定。声明不能证明调用顺序。源码树未截断；本次未发现皮肤/Persona/FrameUpdate/ThreadOwner 对应的原生 .cpp 实现。

| 路径 | 完整原文 SHA256 | 内容类别 |
| --- | --- | --- |
| `src-client/mc/client/components/ClientSkinSystem.h` | `a4e18b58e76eb61d52c258b0debc138a1c248b1ed5c4761314522936161d5662` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/model/Geometry.h` | `687d96d6941c7c1b3302ee8c891f8fe5382f26073e91186f8f42deb08c054948` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/model/GeometryGroup.h` | `7cc117e5341bde1b0b50947c9c9566c8885f3827ab3e693e086cbd8cab0946dd` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/model/GeometryInfo.h` | `6f802450a9f21cef38796fa8bf645a48581111f48a40eead12779b2b42147ba7` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/model/GeometryPtr.h` | `494cfe4ecf7c10ae6e230ade57fdd3c2f995701211577eaf4346581fa63ad102` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/network/PersonaNetworkHandlerDelegate.h` | `ec5a3d4f6f9c6f1bc656f7814943a6889d9a105f70aa46c4dcad84c7672a06cc` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/network/SkinProcessingRequest.h` | `e5a6efd9a408f9c273cdc15497811ea136fe76099aaa6d5adb26aaa5ddcd505e` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/persona/Skin.h` | `aec391634c7b4c53998fd737693b31aac39ede44f5f78a5fb9ff13b4607fe43a` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/persona/SkinRepository.h` | `8adf45f554b29a3fa2a02912531a9af45a9b6672dfabed572d76315ec627d291` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/persona/character/PersonaAppearance.h` | `f1ee8575ad01c2b671dc44c0b6aa39cced2ea4d871fe2b531e09e03d6a0bb776` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/renderer/FrameUpdateContext.h` | `97d10132b8e8ab91aedb4003e2786f15f594d1f31daa0a18ce41f39f3a4d65be` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/renderer/TextureGroup.h` | `1bf27b524b47e2595782bcb76192a7ef420c4a2061b2f0a26314b6c6c71f22bd` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/renderer/actor/ActorRenderData.h` | `d04bdf91dcf63aec1322970edf5d9d073ee7f375beee16e5c14d046ec04b706b` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/client/world/actor/animation/ClientAnimationComponent.h` | `86902267574ab367ab3a8cb3ebe696181bcdbf2bc301d44c5a6a1b433195be14` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/deps/minecraft_renderer/resources/ClientTexture.h` | `3e8455d1a040b2b7899f20d41d1f7ed24c6a6d2f1c6c0291328cebbcee357bb8` | 类型布局和函数声明，非原生实现 |
| `src-client/mc/world/actor/player/SkinInfoData.h` | `8315f7920155b89aae176815bb5bc34c700ae717e9dc9551209eb7e63c9063c4` | 类型布局和函数声明，非原生实现 |
| `src-server/mc/client/components/ClientSkinSystem.h` | `fe497db92e5f6b06252f21d1367ddfbbf3552f796510156f3be6d6e37a938e71` | server 空类/占位声明 |
| `src-server/mc/client/model/Geometry.h` | `89d76181ab9e14edd6fa9cfddd6732e4ffbe4f81be49c43928bb32205ff3e1d8` | server 空类/占位声明 |
| `src-server/mc/client/model/GeometryGroup.h` | `892b5e9edaa2ea8060458d195b6a0bbc5159553a97a854563fabfb38aeb85918` | server 空类/占位声明 |
| `src-server/mc/client/model/GeometryInfo.h` | `18df7003c67c35fcf1c11e198d782e57bf01255f78e5be91199ae1dd6c8d1255` | server 空类/占位声明 |
| `src-server/mc/client/model/GeometryPtr.h` | `ad714c0869aa8af8d00128f6e0317d22bb731e3ebe4a9671d65a8095b84f2308` | server 空类/占位声明 |
| `src-server/mc/client/network/PersonaNetworkHandlerDelegate.h` | `fdcb029a010cda42f3a5cd6531546a47da085c1305fd9367999d389420cd509f` | server 空类/占位声明 |
| `src-server/mc/client/network/SkinProcessingRequest.h` | `756776a97fe1e38a8da5c0d16241acc6a81b947f454e3a48a897273681faa419` | server 空类/占位声明 |
| `src-server/mc/client/persona/Skin.h` | `f9f884cba4816ffc2033d2fa882cc38ba59780209dabacbfb4de29b5c4af36a7` | server 空类/占位声明 |
| `src-server/mc/client/persona/SkinRepository.h` | `ed0b0a35814cc1c7060896ad01c9900571c310bcc1d4f2eff7dbeb6eb9c77747` | server 空类/占位声明 |
| `src-server/mc/client/persona/character/PersonaAppearance.h` | `c386373106bd016cc7c28ee558247e1a43fe77bf784cec1faa3c50425517a11a` | server 空类/占位声明 |
| `src-server/mc/client/renderer/FrameUpdateContext.h` | `5183c38da7e6613ed833a35ca6f9c942b28beb453d2e11ec61f19f439611cd8e` | server 空类/占位声明 |
| `src-server/mc/client/renderer/TextureGroup.h` | `cf50e439c96f18a716af4b2285bd676c2661f5e63a975eeb368ce4d088b9371a` | server 空类/占位声明 |
| `src-server/mc/client/renderer/actor/ActorRenderData.h` | `99908f92d79b4a2b7db7cc575363990a218b7d0da254cddd706289907ad38880` | server 空类/占位声明 |
| `src-server/mc/client/world/actor/animation/ClientAnimationComponent.h` | `af167b8b713845d1750128d21977c1bf07ef17c08a50cf2dbafd1c0356e4f8e5` | server 空类/占位声明 |
| `src-server/mc/deps/minecraft_renderer/resources/ClientTexture.h` | `3cbcea2631d3bc6494f4b4abd6f95e6bd4dddd58c4bb82fe7806edb62638f9c2` | server 空类/占位声明 |
| `src-server/mc/world/actor/player/SkinInfoData.h` | `19e0212ef63b33ebb9de9811adcc3e73eb325ee845b87fcc97e7d36ede9e4b47` | server 空类/占位声明 |
| `src/mc/client/renderer/FrameUpdateContextBase.h` | `a289a4bed2523e6c2d585d0a4da3eb18403b3d0f3df6ea2cb795d548bff306d7` | 空基类声明，未解释其完整性 |
| `src/mc/deps/core/image/Image.cpp` | `8ffd2bdd9229132b3562290d77d8aabb7edd167be3fe1b8ef2ac1cc3b55bfadd` | LL 图像工具实现；不包含皮肤发布协议 |
| `src/mc/util/ThreadOwner.h` | `ba656ef05eaf67e632438ce940828bce681cde3b7076c66f8264c9ad68ed46fe` | 模板字段，未声明读取/锁定/线程转移接口 |
| `src/mc/world/actor/RenderParams.h` | `a2946f36a13d62bd386a8e51bfaecc8b0aee41b25d56e47d12439a8754829428` | 类型布局和函数声明，非原生实现 |
| `src/mc/world/actor/player/SerializedSkinImpl.h` | `35db97e75ea9fabb5fcc9685a2db275e303b369fc7dd1a0406aecbcccb76089f` | 类型布局和函数声明，非原生实现 |
| `src/mc/world/actor/player/SerializedSkinRef.h` | `52e185b94553d0119f505f9d703e4c13feec934e238ceca94d61ed0b8a83c023` | 类型布局和函数声明，非原生实现 |

读取方法：将表中路径接到 `https://raw.githubusercontent.com/LiteLDev/LeviLamina/v26.60.3/` 后；网络原文只读取得并计算哈希，不据声明补出原生实现。
