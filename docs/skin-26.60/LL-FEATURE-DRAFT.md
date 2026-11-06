# LL 主仓 feature request 草稿（未提交）

## Title

Restore read-only ThreadOwner skin access and ownership semantics on 26.60.3

## Platform

Client consumption; ThreadOwner and SerializedSkinRef declarations are shared under `src/mc`.

## Request

Restore the existing read-only access/check interface and semantics for `Bedrock::Application::ThreadOwner<SerializedSkinImpl, 0>`, including uninitialized ownership, permitted reading threads, writer exclusion or ownership transfer, and any existing native render window that permits coherent current-local-player skin metadata access.

## Justification

TACZ needs a permitted coherent read of the current local player's classic skin metadata before borrowing its published render texture.
