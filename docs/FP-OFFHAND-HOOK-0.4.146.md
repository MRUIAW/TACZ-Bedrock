# First-person offhand rendering in 0.4.146

When the main hand is empty or holds a vanilla item, Bedrock's native `ItemInHandRenderer::renderFirstPerson` submits the offhand item through `renderItemNew` (`MCNAPI`) and `renderObject` (`MCAPI`). TaCZ hooks the exported `renderObject` declared in `mc/client/renderer/game/ItemInHandRenderer.h:296-301`.

```cpp
MCAPI void renderObject(
    ::BaseActorRenderContext&       renderContext,
    ::ItemRenderCall const&         renderObject,
    ::dragon::RenderMetadata const& renderMetadata,
    ::ItemContextFlags              itemFlags
);
```

During the native first-person pass, the hook compares the incoming render call with the local player's TaCZ offhand call obtained through `getRenderCallAtFrame` (`MCAPI`, lines 270–271). It passes shared main-hand and offhand render calls through to Bedrock. A matched offhand gun suppresses the placeholder. A matched attachment or ammo item uses the world matrix already positioned by Bedrock for the left hand, composed with the TaCZ model basis.

At startup, `[fp-offhand] ItemInHandRenderer::renderObject hook=true` confirms installation. The same message reports `hook=false` when installation fails and Bedrock continues with its native `renderObject`. The first offhand match check logged per render resource scope appears as `[fp-offhand-obj] match={} flags=0x{:x} kind={} id={}`. The hook calls `origin` when the call fails to match, a replacement draw fails, or an exception occurs. Render exceptions are logged once per resource scope.

The hook uses `ll::memory::HookPriority::Normal` so Arke's `Highest` hook keeps its priority. Replacement draws stay synchronously inside the native first-person hand pass and use the existing render context.
