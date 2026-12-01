#pragma once

#include "plume_render_interface_types.h"
#include <webgpu/webgpu.h>

namespace plume_webgpu {

// Maps only formats that can be represented without changing channel order,
// precision, or interpretation. Returns false for typeless, packed,
// three-component, and compressed formats until feature negotiation exists.
bool toWebGPUTextureFormat(plume::RenderFormat source,
                           WGPUTextureFormat& destination);

// The reverse mapping is intentionally limited to formats with an exact
// RenderFormat counterpart in the pinned plume revision.
bool fromWebGPUTextureFormat(WGPUTextureFormat source,
                             plume::RenderFormat& destination);

} // namespace plume_webgpu
