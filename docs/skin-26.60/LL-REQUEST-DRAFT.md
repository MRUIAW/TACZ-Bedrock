# mcapi-requests 草稿（未提交）

## Version

LeviLamina 26.60.3 / Minecraft Bedrock 1.26.60

## Platform

Client

## Symbols

```text
__imp_?_applyPlayerSkin@PersonaNetworkHandlerDelegate@@QEAAXAEAVIClientInstance@@AEBVSkinProcessingRequest@@AEBVSerializedSkinRef@@PEBUImage@mce@@3@Z
__imp_?_removeOldSkinProcessRequests@PersonaNetworkHandlerDelegate@@QEAAXAEBVUUID@mce@@@Z
```

## Classes

None.

## Justification

TACZ needs to identify applied and cancelled local-player skin requests before borrowing the current classic skin render resource.
