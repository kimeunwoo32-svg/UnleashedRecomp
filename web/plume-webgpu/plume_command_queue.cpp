#include "plume_command_queue.h"
#include "plume_swapchain.h"

#include <algorithm>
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
    graphicsLayout_ = nullptr;
    graphicsBindGroups_.clear();
    indexBuffer_ = nullptr;
    indexOffset_ = indexSize_ = 0;
    indexFormat_ = WGPUIndexFormat_Undefined;
    hasIndexBuffer_ = false;
    framebuffer_ = nullptr;
    pipeline_ = nullptr;
    hasViewport_ = false;
    hasScissor_ = false;
    pendingDepthClear_ = false;
    pendingDepthClearValue_ = 1.0f;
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

    WGPURenderPassDepthStencilAttachment depthAttachment{};
    const bool hasDepth = framebuffer_->hasDepth();
    if (hasDepth) {
        activeDepthView_ = framebuffer_->createDepthView();
        if (!activeDepthView_ || (pendingDepthClear_ && framebuffer_->depthReadOnly())) {
            rejectUnsupported();
            endRenderPass();
            return false;
        }
        depthAttachment.view = activeDepthView_;
        depthAttachment.depthReadOnly = framebuffer_->depthReadOnly();
        if (depthAttachment.depthReadOnly) {
            depthAttachment.depthLoadOp = WGPULoadOp_Undefined;
            depthAttachment.depthStoreOp = WGPUStoreOp_Undefined;
        } else {
            depthAttachment.depthLoadOp =
                pendingDepthClear_ ? WGPULoadOp_Clear : WGPULoadOp_Load;
            depthAttachment.depthStoreOp = WGPUStoreOp_Store;
            depthAttachment.depthClearValue = pendingDepthClearValue_;
        }
        depthAttachment.stencilLoadOp = WGPULoadOp_Undefined;
        depthAttachment.stencilStoreOp = WGPUStoreOp_Undefined;
        depthAttachment.stencilReadOnly = true;
    } else if (pendingDepthClear_) {
        rejectUnsupported();
        endRenderPass();
        return false;
    }

    WGPURenderPassDescriptor passDesc{};
    passDesc.colorAttachmentCount = 1;
    passDesc.colorAttachments = &colorAttachment;
    passDesc.depthStencilAttachment = hasDepth ? &depthAttachment : nullptr;
    renderPass_ = wgpuCommandEncoderBeginRenderPass(encoder_, &passDesc);
    if (!renderPass_) {
        rejectUnsupported();
        endRenderPass();
        return false;
    }
    pendingDepthClear_ = false;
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
    if (activeDepthView_) {
        wgpuTextureViewRelease(activeDepthView_);
        activeDepthView_ = nullptr;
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
    for (uint32_t i = 0; i < graphicsBindGroups_.size(); ++i) {
        if (graphicsBindGroups_[i]) {
            wgpuRenderPassEncoderSetBindGroup(
                renderPass_, i, graphicsBindGroups_[i], 0, nullptr);
        }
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
void CommandList::setGraphicsPipelineLayout(const plume::RenderPipelineLayout* layout) {
    const auto* webLayout = dynamic_cast<const PipelineLayout*>(layout);
    if (!webLayout || !webLayout->handle()) {
        rejectUnsupported();
        return;
    }
    graphicsLayout_ = webLayout;
    if (graphicsBindGroups_.size() > graphicsLayout_->bindGroupCount()) {
        rejectUnsupported();
    }
}

void CommandList::setGraphicsPushConstants(uint32_t, const void*, uint32_t, uint32_t) {
    // WebGPU core has no push-constant facility. This remains unsupported until
    // shader translation can lower plume push constants to uniform bindings.
    rejectUnsupported();
}

void CommandList::setGraphicsDescriptorSet(
    plume::RenderDescriptorSet* descriptorSet, uint32_t setIndex) {
    const auto* webSet = dynamic_cast<const DescriptorSet*>(descriptorSet);
    if (!webSet || !webSet->handle() || setIndex >= 4 ||
        (graphicsLayout_ && setIndex >= graphicsLayout_->bindGroupCount())) {
        rejectUnsupported();
        return;
    }
    if (graphicsBindGroups_.size() <= setIndex) {
        graphicsBindGroups_.resize(setIndex + 1, nullptr);
    }
    graphicsBindGroups_[setIndex] = webSet->handle();
    if (renderPass_) {
        wgpuRenderPassEncoderSetBindGroup(
            renderPass_, setIndex, webSet->handle(), 0, nullptr);
    }
}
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

void CommandList::clearDepthStencil(bool clearDepth, bool clearStencil, float depth,
                                    uint32_t, const plume::RenderRect* clearRects,
                                    uint32_t clearRectsCount) {
    if (clearStencil || clearRects || clearRectsCount != 0) {
        rejectUnsupported();
        return;
    }
    if (!clearDepth) return;
    if (renderPass_ || !framebuffer_ || !framebuffer_->hasDepth() ||
        framebuffer_->depthReadOnly() || depth < 0.0f || depth > 1.0f) {
        rejectUnsupported();
        return;
    }
    pendingDepthClear_ = true;
    pendingDepthClearValue_ = depth;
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

void CommandList::copyTextureRegion(
    const plume::RenderTextureCopyLocation& dstLocation,
    const plume::RenderTextureCopyLocation& srcLocation,
    uint32_t dstX, uint32_t dstY, uint32_t dstZ,
    const plume::RenderBox* srcBox) {
    if (!recording_ || !encoder_) {
        rejectUnsupported();
        return;
    }

    const auto* dstTexture = dstLocation.type == plume::RenderTextureCopyType::SUBRESOURCE
        ? dynamic_cast<const Texture*>(dstLocation.texture) : nullptr;
    const auto* srcTexture = srcLocation.type == plume::RenderTextureCopyType::SUBRESOURCE
        ? dynamic_cast<const Texture*>(srcLocation.texture) : nullptr;
    const auto* dstBuffer = dstLocation.type == plume::RenderTextureCopyType::PLACED_FOOTPRINT
        ? dynamic_cast<const Buffer*>(dstLocation.buffer) : nullptr;
    const auto* srcBuffer = srcLocation.type == plume::RenderTextureCopyType::PLACED_FOOTPRINT
        ? dynamic_cast<const Buffer*>(srcLocation.buffer) : nullptr;

    auto mipExtent = [](const Texture* texture, uint32_t mip,
                        uint32_t& width, uint32_t& height) {
        if (!texture || mip >= texture->mipLevels()) return false;
        width = std::max(1u, texture->width() >> mip);
        height = std::max(1u, texture->height() >> mip);
        return true;
    };

    uint32_t copyWidth = 0;
    uint32_t copyHeight = 0;
    uint32_t copyDepth = 1;
    WGPUOrigin3D sourceOrigin{};
    WGPUOrigin3D destinationOrigin{dstX, dstY, dstZ};

    if (srcTexture) {
        uint32_t sourceWidth = 0, sourceHeight = 0;
        if (!mipExtent(srcTexture, srcLocation.subresource.mipLevel,
                       sourceWidth, sourceHeight) ||
            srcLocation.subresource.arrayIndex >= srcTexture->arraySize()) {
            rejectUnsupported();
            return;
        }
        sourceOrigin.z = srcLocation.subresource.arrayIndex;
        if (srcBox) {
            if (srcBox->left < 0 || srcBox->top < 0 || srcBox->front < 0 ||
                srcBox->right <= srcBox->left || srcBox->bottom <= srcBox->top ||
                srcBox->back <= srcBox->front ||
                static_cast<uint32_t>(srcBox->right) > sourceWidth ||
                static_cast<uint32_t>(srcBox->bottom) > sourceHeight ||
                srcBox->back > 1) {
                rejectUnsupported();
                return;
            }
            sourceOrigin.x = static_cast<uint32_t>(srcBox->left);
            sourceOrigin.y = static_cast<uint32_t>(srcBox->top);
            sourceOrigin.z += static_cast<uint32_t>(srcBox->front);
            copyWidth = static_cast<uint32_t>(srcBox->right - srcBox->left);
            copyHeight = static_cast<uint32_t>(srcBox->bottom - srcBox->top);
            copyDepth = static_cast<uint32_t>(srcBox->back - srcBox->front);
        } else {
            copyWidth = sourceWidth;
            copyHeight = sourceHeight;
        }
    } else if (srcBuffer) {
        const auto& footprint = srcLocation.placedFootprint;
        const uint32_t pixelSize = plume::RenderFormatSize(footprint.format);
        if (srcBox || pixelSize == 0 || footprint.width == 0 ||
            footprint.height == 0 || footprint.depth != 1 ||
            footprint.rowWidth < footprint.width ||
            footprint.offset % 256 != 0 ||
            uint64_t(footprint.rowWidth) * pixelSize > UINT32_MAX) {
            rejectUnsupported();
            return;
        }
        copyWidth = footprint.width;
        copyHeight = footprint.height;
        copyDepth = footprint.depth;
    } else {
        rejectUnsupported();
        return;
    }

    if (copyWidth == 0 || copyHeight == 0 || copyDepth != 1) {
        rejectUnsupported();
        return;
    }

    WGPUExtent3D copySize{};
    copySize.width = copyWidth;
    copySize.height = copyHeight;
    copySize.depthOrArrayLayers = copyDepth;

    endRenderPass();

    if (dstTexture && srcTexture) {
        uint32_t destinationWidth = 0, destinationHeight = 0;
        if (!mipExtent(dstTexture, dstLocation.subresource.mipLevel,
                       destinationWidth, destinationHeight) ||
            dstTexture->isDepth() || srcTexture->isDepth() ||
            dstLocation.subresource.arrayIndex >= dstTexture->arraySize() ||
            dstZ != 0 || dstLocation.subresource.arrayIndex + dstZ >= dstTexture->arraySize() ||
            dstX > destinationWidth || copyWidth > destinationWidth - dstX ||
            dstY > destinationHeight || copyHeight > destinationHeight - dstY ||
            dstZ != 0 || dstTexture->format() != srcTexture->format()) {
            rejectUnsupported();
            return;
        }

        WGPUImageCopyTexture source{};
        source.texture = srcTexture->handle();
        source.mipLevel = srcLocation.subresource.mipLevel;
        source.origin = sourceOrigin;
        source.aspect = WGPUTextureAspect_All;

        WGPUImageCopyTexture destination{};
        destination.texture = dstTexture->handle();
        destination.mipLevel = dstLocation.subresource.mipLevel;
        destination.origin = destinationOrigin;
        destination.origin.z += dstLocation.subresource.arrayIndex;
        destination.aspect = WGPUTextureAspect_All;

        wgpuCommandEncoderCopyTextureToTexture(
            encoder_, &source, &destination, &copySize);
        return;
    }

    if (dstTexture && srcBuffer) {
        const auto& footprint = srcLocation.placedFootprint;
        uint32_t destinationWidth = 0, destinationHeight = 0;
        const uint32_t pixelSize = plume::RenderFormatSize(footprint.format);
        const uint64_t bytesPerRow = uint64_t(footprint.rowWidth) * pixelSize;
        const uint64_t requiredSize = footprint.offset +
            bytesPerRow * footprint.height * footprint.depth;
        if (!mipExtent(dstTexture, dstLocation.subresource.mipLevel,
                       destinationWidth, destinationHeight) ||
            dstTexture->isDepth() ||
            dstLocation.subresource.arrayIndex >= dstTexture->arraySize() ||
            dstZ != 0 || dstLocation.subresource.arrayIndex + dstZ >= dstTexture->arraySize() ||
            dstTexture->format() != footprint.format ||
            dstX > destinationWidth || copyWidth > destinationWidth - dstX ||
            dstY > destinationHeight || copyHeight > destinationHeight - dstY ||
            dstZ != 0 || requiredSize > srcBuffer->size() ||
            bytesPerRow > UINT32_MAX ||
            (copyHeight > 1 && (bytesPerRow % 256) != 0)) {
            rejectUnsupported();
            return;
        }

        WGPUImageCopyBuffer source{};
        source.buffer = srcBuffer->handle();
        source.layout.offset = footprint.offset;
        source.layout.bytesPerRow = static_cast<uint32_t>(bytesPerRow);
        source.layout.rowsPerImage = footprint.height;

        WGPUImageCopyTexture destination{};
        destination.texture = dstTexture->handle();
        destination.mipLevel = dstLocation.subresource.mipLevel;
        destination.origin = destinationOrigin;
        destination.origin.z += dstLocation.subresource.arrayIndex;
        destination.aspect = WGPUTextureAspect_All;

        wgpuCommandEncoderCopyBufferToTexture(
            encoder_, &source, &destination, &copySize);
        return;
    }

    if (dstBuffer && srcTexture) {
        const auto& footprint = dstLocation.placedFootprint;
        uint32_t sourceWidth = 0, sourceHeight = 0;
        const uint32_t pixelSize = plume::RenderFormatSize(footprint.format);
        const uint64_t bytesPerRow = uint64_t(footprint.rowWidth) * pixelSize;
        const uint64_t requiredSize = footprint.offset +
            bytesPerRow * footprint.height * footprint.depth;
        if (!mipExtent(srcTexture, srcLocation.subresource.mipLevel,
                       sourceWidth, sourceHeight) ||
            srcTexture->isDepth() || dstX != 0 || dstY != 0 || dstZ != 0 ||
            srcLocation.subresource.arrayIndex >= srcTexture->arraySize() ||
            srcTexture->format() != footprint.format ||
            footprint.width < copyWidth || footprint.height < copyHeight ||
            footprint.depth != 1 || footprint.rowWidth < copyWidth ||
            footprint.offset % 256 != 0 || requiredSize > dstBuffer->size() ||
            bytesPerRow > UINT32_MAX ||
            (copyHeight > 1 && (bytesPerRow % 256) != 0) ||
            sourceOrigin.x > sourceWidth || copyWidth > sourceWidth - sourceOrigin.x ||
            sourceOrigin.y > sourceHeight || copyHeight > sourceHeight - sourceOrigin.y ||
            sourceOrigin.z != srcLocation.subresource.arrayIndex) {
            rejectUnsupported();
            return;
        }

        WGPUImageCopyTexture source{};
        source.texture = srcTexture->handle();
        source.mipLevel = srcLocation.subresource.mipLevel;
        source.origin = sourceOrigin;
        source.aspect = WGPUTextureAspect_All;

        WGPUImageCopyBuffer destination{};
        destination.buffer = dstBuffer->handle();
        destination.layout.offset = footprint.offset;
        destination.layout.bytesPerRow = static_cast<uint32_t>(bytesPerRow);
        destination.layout.rowsPerImage = footprint.height;

        wgpuCommandEncoderCopyTextureToBuffer(
            encoder_, &source, &destination, &copySize);
        return;
    }

    rejectUnsupported();
}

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

void CommandList::copyTexture(const plume::RenderTexture* dst,
                              const plume::RenderTexture* src) {
    const auto* destination = dynamic_cast<const Texture*>(dst);
    const auto* source = dynamic_cast<const Texture*>(src);
    if (!destination || !source ||
        destination->width() != source->width() ||
        destination->height() != source->height() ||
        destination->format() != source->format() ||
        destination->arraySize() != source->arraySize() ||
        destination->mipLevels() != source->mipLevels()) {
        rejectUnsupported();
        return;
    }
    for (uint32_t layer = 0; layer < source->arraySize(); ++layer) {
        for (uint32_t mip = 0; mip < source->mipLevels(); ++mip) {
            const auto dstLocation =
                plume::RenderTextureCopyLocation::Subresource(destination, mip, layer);
            const auto srcLocation =
                plume::RenderTextureCopyLocation::Subresource(source, mip, layer);
            copyTextureRegion(dstLocation, srcLocation, 0, 0, 0, nullptr);
        }
    }
}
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
