#include "plume_command_queue.h"
#include "plume_swapchain.h"

#include <utility>

#include <vector>

namespace plume_webgpu {

CommandList::CommandList(WGPUDevice device) : device_(device) {}

CommandList::~CommandList() {
    endRenderPass();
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
    invalid_ = false;
    vertexBuffers_.clear();
    indexBuffer_ = nullptr;
    indexOffset_ = indexSize_ = 0;
    indexFormat_ = WGPUIndexFormat_Undefined;
    hasIndexBuffer_ = false;
    framebuffer_ = nullptr;
    pipeline_ = nullptr;
    hasViewport_ = false;
    hasScissor_ = false;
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
    endRenderPass();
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

void CommandList::barriers(plume::RenderBarrierStages,
                           const plume::RenderBufferBarrier*, uint32_t,
                           const plume::RenderTextureBarrier*, uint32_t) {
    // WebGPU performs resource hazard tracking and layout transitions
    // implicitly; explicit plume barriers have no direct WebGPU command.
}
void CommandList::dispatch(uint32_t, uint32_t, uint32_t) { rejectUnsupported(); }
void CommandList::traceRays(uint32_t, uint32_t, uint32_t, plume::RenderBufferReference,
                            const plume::RenderShaderBindingGroupsInfo&) { rejectUnsupported(); }

bool CommandList::beginRenderPass(bool clear, const plume::RenderColor& color) {
    if (renderPass_) return !invalid_;
    if (!recording_ || !encoder_ || !framebuffer_ || invalid_) {
        rejectUnsupported();
        return false;
    }

    activeColorView_ = framebuffer_->createColorView();
    if (!activeColorView_) {
        rejectUnsupported();
        return false;
    }

    WGPURenderPassColorAttachment colorAttachment{};
    colorAttachment.view = activeColorView_;
    colorAttachment.depthSlice = WGPU_DEPTH_SLICE_UNDEFINED;
    colorAttachment.resolveTarget = nullptr;
    colorAttachment.loadOp = clear ? WGPULoadOp_Clear : WGPULoadOp_Load;
    colorAttachment.storeOp = WGPUStoreOp_Store;
    colorAttachment.clearValue.r = color.r;
    colorAttachment.clearValue.g = color.g;
    colorAttachment.clearValue.b = color.b;
    colorAttachment.clearValue.a = color.a;

    WGPURenderPassDescriptor passDesc{};
    passDesc.colorAttachmentCount = 1;
    passDesc.colorAttachments = &colorAttachment;
    renderPass_ = wgpuCommandEncoderBeginRenderPass(encoder_, &passDesc);
    if (!renderPass_) {
        rejectUnsupported();
        return false;
    }
    applyRenderState();
    return true;
}

void CommandList::endRenderPass() {
    if (renderPass_) {
        wgpuRenderPassEncoderEnd(renderPass_);
        wgpuRenderPassEncoderRelease(renderPass_);
        renderPass_ = nullptr;
    }
    if (activeColorView_) {
        wgpuTextureViewRelease(activeColorView_);
        activeColorView_ = nullptr;
    }
}

void CommandList::applyRenderState() {
    if (!renderPass_) return;
    if (pipeline_ && pipeline_->handle()) {
        wgpuRenderPassEncoderSetPipeline(renderPass_, pipeline_->handle());
    }
    for (const auto& binding : vertexBuffers_) {
        wgpuRenderPassEncoderSetVertexBuffer(
            renderPass_, binding.slot, binding.buffer, binding.offset, binding.size);
    }
    if (hasIndexBuffer_ && indexBuffer_) {
        wgpuRenderPassEncoderSetIndexBuffer(
            renderPass_, indexBuffer_, indexFormat_, indexOffset_, indexSize_);
    }
    if (hasViewport_) {
        wgpuRenderPassEncoderSetViewport(
            renderPass_, viewport_.x, viewport_.y, viewport_.width,
            viewport_.height, viewport_.minDepth, viewport_.maxDepth);
    }
    if (hasScissor_) {
        wgpuRenderPassEncoderSetScissorRect(
            renderPass_, static_cast<uint32_t>(scissor_.left),
            static_cast<uint32_t>(scissor_.top),
            static_cast<uint32_t>(scissor_.right - scissor_.left),
            static_cast<uint32_t>(scissor_.bottom - scissor_.top));
    }
}

void CommandList::drawInstanced(uint32_t vertexCount, uint32_t instanceCount,
                                uint32_t startVertex, uint32_t startInstance) {
    if (!beginRenderPass(false) || !pipeline_ || vertexBuffers_.empty()) {
        rejectUnsupported();
        return;
    }
    wgpuRenderPassEncoderDraw(renderPass_, vertexCount, instanceCount,
                              startVertex, startInstance);
}

void CommandList::drawIndexedInstanced(uint32_t indexCount, uint32_t instanceCount,
                                       uint32_t startIndex, int32_t baseVertex,
                                       uint32_t startInstance) {
    if (!beginRenderPass(false) || !pipeline_ || vertexBuffers_.empty() ||
        !hasIndexBuffer_ || !indexBuffer_) {
        rejectUnsupported();
        return;
    }
    const uint64_t indexStride =
        indexFormat_ == WGPUIndexFormat_Uint16 ? 2u : 4u;
    const uint64_t firstByte = uint64_t(startIndex) * indexStride;
    const uint64_t drawBytes = uint64_t(indexCount) * indexStride;
    if (firstByte > indexSize_ || drawBytes > indexSize_ - firstByte) {
        rejectUnsupported();
        return;
    }
    wgpuRenderPassEncoderDrawIndexed(renderPass_, indexCount, instanceCount,
                                     startIndex, baseVertex, startInstance);
}

void CommandList::setPipeline(const plume::RenderPipeline* pipeline) {
    const auto* graphics = dynamic_cast<const GraphicsPipeline*>(pipeline);
    if (!graphics || !graphics->handle()) {
        rejectUnsupported();
        return;
    }
    pipeline_ = graphics;
    if (renderPass_) {
        wgpuRenderPassEncoderSetPipeline(renderPass_, pipeline_->handle());
    }
}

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

void CommandList::setIndexBuffer(const plume::RenderIndexBufferView* view) {
    if (!view) { rejectUnsupported(); return; }
    const auto* buffer = dynamic_cast<const Buffer*>(view->buffer.ref);
    WGPUIndexFormat format = WGPUIndexFormat_Undefined;
    uint64_t stride = 0;
    if (view->format == plume::RenderFormat::R16_UINT) {
        format = WGPUIndexFormat_Uint16; stride = 2;
    } else if (view->format == plume::RenderFormat::R32_UINT) {
        format = WGPUIndexFormat_Uint32; stride = 4;
    } else {
        rejectUnsupported(); return;
    }
    if (!buffer || !buffer->supportsIndexUsage() || view->size == 0 || (view->buffer.offset % stride) != 0 ||
        (view->size % stride) != 0 ||
        view->buffer.offset > buffer->size() ||
        view->size > buffer->size() - view->buffer.offset) {
        rejectUnsupported(); return;
    }
    indexBuffer_ = buffer->handle();
    indexOffset_ = view->buffer.offset;
    indexSize_ = view->size;
    indexFormat_ = format;
    hasIndexBuffer_ = true;
    if (renderPass_) {
        wgpuRenderPassEncoderSetIndexBuffer(
            renderPass_, indexBuffer_, indexFormat_, indexOffset_, indexSize_);
    }
}

void CommandList::setVertexBuffers(uint32_t startSlot,
                                   const plume::RenderVertexBufferView* views,
                                   uint32_t viewCount,
                                   const plume::RenderInputSlot* inputSlots) {
    if (!views || viewCount == 0 || viewCount > 8) {
        rejectUnsupported(); return;
    }
    for (uint32_t i = 0; i < viewCount; ++i) {
        const auto* buffer = dynamic_cast<const Buffer*>(views[i].buffer.ref);
        const uint32_t slot = inputSlots ? inputSlots[i].index : startSlot + i;
        if (!buffer || !buffer->supportsVertexUsage() || slot >= 8 || views[i].size == 0 ||
            (inputSlots && inputSlots[i].classification !=
                plume::RenderInputSlotClassification::PER_VERTEX_DATA) ||
            views[i].buffer.offset > buffer->size() ||
            views[i].size > buffer->size() - views[i].buffer.offset) {
            rejectUnsupported(); return;
        }
        BoundVertexBuffer binding{slot, buffer->handle(),
                                  views[i].buffer.offset, views[i].size};
        auto found = false;
        for (auto& existing : vertexBuffers_) {
            if (existing.slot == slot) {
                existing = binding;
                found = true;
                break;
            }
        }
        if (!found) vertexBuffers_.push_back(binding);
        if (renderPass_) {
            wgpuRenderPassEncoderSetVertexBuffer(
                renderPass_, binding.slot, binding.buffer, binding.offset, binding.size);
        }
    }
}

void CommandList::setViewports(const plume::RenderViewport* viewports,
                               uint32_t count) {
    if (!viewports || count != 1 || viewports[0].isEmpty() ||
        viewports[0].minDepth < 0.0f || viewports[0].maxDepth > 1.0f ||
        viewports[0].minDepth > viewports[0].maxDepth) {
        rejectUnsupported(); return;
    }
    viewport_ = viewports[0];
    hasViewport_ = true;
    if (renderPass_) {
        wgpuRenderPassEncoderSetViewport(
            renderPass_, viewport_.x, viewport_.y, viewport_.width,
            viewport_.height, viewport_.minDepth, viewport_.maxDepth);
    }
}

void CommandList::setScissors(const plume::RenderRect* rects, uint32_t count) {
    if (!rects || count != 1 || rects[0].isEmpty() ||
        rects[0].left < 0 || rects[0].top < 0 ||
        !framebuffer_ ||
        static_cast<uint32_t>(rects[0].right) > framebuffer_->getWidth() ||
        static_cast<uint32_t>(rects[0].bottom) > framebuffer_->getHeight()) {
        rejectUnsupported(); return;
    }
    scissor_ = rects[0];
    hasScissor_ = true;
    if (renderPass_) {
        wgpuRenderPassEncoderSetScissorRect(
            renderPass_, static_cast<uint32_t>(scissor_.left),
            static_cast<uint32_t>(scissor_.top),
            static_cast<uint32_t>(scissor_.right - scissor_.left),
            static_cast<uint32_t>(scissor_.bottom - scissor_.top));
    }
}

void CommandList::setFramebuffer(const plume::RenderFramebuffer* framebuffer) {
    if (!framebuffer) {
        rejectUnsupported(); return;
    }
    const auto* target = dynamic_cast<const Framebuffer*>(framebuffer);
    if (!target || !target->isValid()) {
        rejectUnsupported(); return;
    }
    if (renderPass_) endRenderPass();
    framebuffer_ = target;
    hasScissor_ = false;
}

void CommandList::setDepthBias(float, float, float) { rejectUnsupported(); }

void CommandList::clearColor(uint32_t attachmentIndex, plume::RenderColor color,
                             const plume::RenderRect* clearRects,
                             uint32_t clearRectsCount) {
    if (attachmentIndex != 0 || clearRects || clearRectsCount != 0) {
        rejectUnsupported();
        return;
    }
    endRenderPass();
    if (!beginRenderPass(true, color)) rejectUnsupported();
}

void CommandList::clearDepthStencil(bool clearDepth, bool clearStencil, float,
                                    uint32_t, const plume::RenderRect*,
                                    uint32_t) {
    if (clearDepth || clearStencil) rejectUnsupported();
}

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
    endRenderPass();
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
void CommandList::resetQueryPool(const plume::RenderQueryPool*, uint32_t, uint32_t) {
    // Timestamp queries are optional and are not required for rendering.
}
void CommandList::writeTimestamp(const plume::RenderQueryPool*, uint32_t) {
    // No timestamp query feature is requested by this adapter yet.
}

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
    // All plume queues currently target the same WGPUQueue, whose submission
    // order provides the ordering represented by these logical sync objects.
    (void)waitSemaphores;
    (void)signalSemaphores;
    (void)waitSemaphoreCount;
    (void)signalSemaphoreCount;
    (void)signalFence;
    if (!queue_ || !commandLists || commandListCount == 0) {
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
