#include "plume_command_queue.h"
#include "plume_swapchain.h"

#include <utility>

#include <vector>

namespace plume_webgpu {

CommandList::CommandList(WGPUDevice device) : device_(device) {}

CommandList::~CommandList() {
    if (encoder_) {
        wgpuCommandEncoderRelease(encoder_);
        encoder_ = nullptr;
    }
    if (commandBuffer_) {
        wgpuCommandBufferRelease(commandBuffer_);
        commandBuffer_ = nullptr;
    }
}

void CommandList::begin() {
    if (!device_ || recording_ || encoder_ || commandBuffer_) {
        invalid_ = true;
        return;
    }
    WGPUCommandEncoderDescriptor desc{};
    encoder_ = wgpuDeviceCreateCommandEncoder(device_, &desc);
    recording_ = encoder_ != nullptr;
    invalid_ = !recording_;
}

void CommandList::end() {
    if (!recording_ || !encoder_) {
        invalid_ = true;
        return;
    }
    WGPUCommandBufferDescriptor desc{};
    commandBuffer_ = wgpuCommandEncoderFinish(encoder_, &desc);
    wgpuCommandEncoderRelease(encoder_);
    encoder_ = nullptr;
    recording_ = false;
    if (!commandBuffer_) {
        invalid_ = true;
    }
}

void CommandList::rejectUnsupported() {
    invalid_ = true;
}

void CommandList::barriers(plume::RenderBarrierStages, const plume::RenderBufferBarrier*,
                           uint32_t bufferCount, const plume::RenderTextureBarrier*,
                           uint32_t textureCount) {
    if (bufferCount != 0 || textureCount != 0) rejectUnsupported();
}
void CommandList::dispatch(uint32_t, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::traceRays(uint32_t, uint32_t, uint32_t, plume::RenderBufferReference,
                            const plume::RenderShaderBindingGroupsInfo&) { rejectUnsupported(); }
void CommandList::drawInstanced(uint32_t, uint32_t, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::drawIndexedInstanced(uint32_t, uint32_t, uint32_t, int32_t, uint32_t) { rejectUnsupported(); }
void CommandList::setPipeline(const plume::RenderPipeline*) { rejectUnsupported(); }
void CommandList::setComputePipelineLayout(const plume::RenderPipelineLayout*) { rejectUnsupported(); }
void CommandList::setComputePushConstants(uint32_t, const void*, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::setComputeDescriptorSet(plume::RenderDescriptorSet*, uint32_t) { rejectUnsupported(); }
void CommandList::setGraphicsPipelineLayout(const plume::RenderPipelineLayout*) { rejectUnsupported(); }
void CommandList::setGraphicsPushConstants(uint32_t, const void*, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::setGraphicsDescriptorSet(plume::RenderDescriptorSet*, uint32_t) { rejectUnsupported(); }
void CommandList::setGraphicsRootDescriptor(plume::RenderBufferReference, uint32_t) { rejectUnsupported(); }
void CommandList::setRaytracingPipelineLayout(const plume::RenderPipelineLayout*) { rejectUnsupported(); }
void CommandList::setRaytracingPushConstants(uint32_t, const void*, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::setRaytracingDescriptorSet(plume::RenderDescriptorSet*, uint32_t) { rejectUnsupported(); }
void CommandList::setIndexBuffer(const plume::RenderIndexBufferView*) { rejectUnsupported(); }
void CommandList::setVertexBuffers(uint32_t, const plume::RenderVertexBufferView*, uint32_t,
                                   const plume::RenderInputSlot*) { rejectUnsupported(); }
void CommandList::setViewports(const plume::RenderViewport*, uint32_t) { rejectUnsupported(); }
void CommandList::setScissors(const plume::RenderRect*, uint32_t) { rejectUnsupported(); }
void CommandList::setFramebuffer(const plume::RenderFramebuffer*) { rejectUnsupported(); }
void CommandList::setDepthBias(float, float, float) { rejectUnsupported(); }
void CommandList::clearColor(uint32_t, plume::RenderColor, const plume::RenderRect*, uint32_t) { rejectUnsupported(); }
void CommandList::clearDepthStencil(bool, bool, float, uint32_t, const plume::RenderRect*, uint32_t) { rejectUnsupported(); }

void CommandList::copyBufferRegion(plume::RenderBufferReference dstRef,
                                   plume::RenderBufferReference srcRef, uint64_t size) {
    const auto* dst = dynamic_cast<const Buffer*>(dstRef.ref);
    const auto* src = dynamic_cast<const Buffer*>(srcRef.ref);
    if (!recording_ || !encoder_ || !dst || !src || size == 0 ||
        (dstRef.offset & 3u) || (srcRef.offset & 3u) || (size & 3u) ||
        dstRef.offset > dst->size() || srcRef.offset > src->size() ||
        size > dst->size() - dstRef.offset || size > src->size() - srcRef.offset) {
        rejectUnsupported();
        return;
    }
    wgpuCommandEncoderCopyBufferToBuffer(
        encoder_, src->handle(), srcRef.offset, dst->handle(), dstRef.offset, size);
}

void CommandList::copyTextureRegion(const plume::RenderTextureCopyLocation&,
                                    const plume::RenderTextureCopyLocation&,
                                    uint32_t, uint32_t, uint32_t, const plume::RenderBox*) { rejectUnsupported(); }

void CommandList::copyBuffer(const plume::RenderBuffer* dst, const plume::RenderBuffer* src) {
    const auto* dstBuffer = dynamic_cast<const Buffer*>(dst);
    const auto* srcBuffer = dynamic_cast<const Buffer*>(src);
    if (!dstBuffer || !srcBuffer || dstBuffer->size() != srcBuffer->size()) {
        rejectUnsupported();
        return;
    }
    copyBufferRegion(plume::RenderBufferReference(dstBuffer),
                     plume::RenderBufferReference(srcBuffer), dstBuffer->size());
}

void CommandList::copyTexture(const plume::RenderTexture*, const plume::RenderTexture*) { rejectUnsupported(); }
void CommandList::resolveTexture(const plume::RenderTexture*, const plume::RenderTexture*) { rejectUnsupported(); }
void CommandList::resolveTextureRegion(const plume::RenderTexture*, uint32_t, uint32_t,
                                       const plume::RenderTexture*, const plume::RenderRect*,
                                       plume::RenderResolveMode) { rejectUnsupported(); }
void CommandList::buildBottomLevelAS(const plume::RenderAccelerationStructure*,
                                     plume::RenderBufferReference,
                                     const plume::RenderBottomLevelASBuildInfo&) { rejectUnsupported(); }
void CommandList::buildTopLevelAS(const plume::RenderAccelerationStructure*,
                                  plume::RenderBufferReference, plume::RenderBufferReference,
                                  const plume::RenderTopLevelASBuildInfo&) { rejectUnsupported(); }
void CommandList::discardTexture(const plume::RenderTexture*) { rejectUnsupported(); }
void CommandList::resetQueryPool(const plume::RenderQueryPool*, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::writeTimestamp(const plume::RenderQueryPool*, uint32_t) { rejectUnsupported(); }

bool CommandList::ready() const {
    return !invalid_ && !recording_ && commandBuffer_ != nullptr;
}

WGPUCommandBuffer CommandList::consume() {
    WGPUCommandBuffer result = commandBuffer_;
    commandBuffer_ = nullptr;
    return result;
}

std::unique_ptr<plume::RenderCommandList> CommandQueue::createCommandList() {
    if (!device_ || !queue_) return nullptr;
    return std::make_unique<CommandList>(device_);
}

std::unique_ptr<plume::RenderSwapChain> CommandQueue::createSwapChain(
    plume::RenderWindow window, uint32_t textureCount, plume::RenderFormat format, uint32_t) {
    if (textureCount == 0) return nullptr;
    auto swapChain = std::make_unique<SwapChain>(instance_, device_, std::move(window), format);
    if (!swapChain->isValid()) return nullptr;
    return std::unique_ptr<plume::RenderSwapChain>(std::move(swapChain));
}

void CommandQueue::executeCommandLists(const plume::RenderCommandList** commandLists,
                                       uint32_t commandListCount,
                                       plume::RenderCommandSemaphore** waitSemaphores,
                                       uint32_t waitSemaphoreCount,
                                       plume::RenderCommandSemaphore** signalSemaphores,
                                       uint32_t signalSemaphoreCount,
                                       plume::RenderCommandFence* signalFence) {
    (void)waitSemaphores;
    (void)signalSemaphores;
    if (!queue_ || !commandLists || commandListCount == 0 ||
        waitSemaphoreCount != 0 || signalSemaphoreCount != 0 || signalFence) {
        return;
    }

    std::vector<CommandList*> lists;
    std::vector<WGPUCommandBuffer> buffers;
    lists.reserve(commandListCount);
    buffers.reserve(commandListCount);

    for (uint32_t i = 0; i < commandListCount; ++i) {
        auto* list = dynamic_cast<CommandList*>(const_cast<plume::RenderCommandList*>(commandLists[i]));
        if (!list || !list->ready()) {
            return;
        }
        lists.push_back(list);
    }

    for (auto* list : lists) {
        WGPUCommandBuffer buffer = list->consume();
        if (!buffer) return;
        buffers.push_back(buffer);
    }

    wgpuQueueSubmit(queue_, static_cast<uint32_t>(buffers.size()), buffers.data());
    for (auto buffer : buffers) {
        wgpuCommandBufferRelease(buffer);
    }
}

void CommandQueue::waitForCommandFence(plume::RenderCommandFence*) {
    // WebGPU completion is asynchronous. plume's synchronous fence contract
    // is not exposed until an async completion adapter is implemented.
}

} // namespace plume_webgpu
