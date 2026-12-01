#include <cstdint>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <d3d12.h>

namespace tacz::client::scopeprobe {

struct D3D12ResourceInfo {
    bool     valid   = false;
    uint64_t width   = 0;
    uint32_t height  = 0;
    int      format  = 0;
    uint32_t samples = 0;
    uint32_t flags   = 0;
};

D3D12ResourceInfo queryD3D12ResourceDesc(void* resourcePtr) {
    D3D12ResourceInfo info;
    if (!resourcePtr) return info;
    auto*                     res  = static_cast<ID3D12Resource*>(resourcePtr);
    D3D12_RESOURCE_DESC const desc = res->GetDesc();
    info.valid                     = true;
    info.width                     = desc.Width;
    info.height                    = desc.Height;
    info.format                    = static_cast<int>(desc.Format);
    info.samples                   = desc.SampleDesc.Count;
    info.flags                     = static_cast<uint32_t>(desc.Flags);
    return info;
}

} // namespace tacz::client::scopeprobe
