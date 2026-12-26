#pragma once
#include "../../interface_d3d11_context.h"
#include "../native_gpu_resource.h"
#include <engine_types/renderer/description/view/image_view_description.h>
#include <platform/errors/renderer_errors.h>
#include <renderer/common/render_handle_mapper.h>
#include <renderer/common/resource_binder.h>

namespace enishi::renderer::directx {
    class ImageViewFactory {
      private:
        const ID3D11Context* context;
        NativeGPUResource& native_resource;
        ResourceBinder& resource_binder;
        RenderHandleMapper& handle_mapper;

      public:
        ImageViewFactory(const ID3D11Context* context,
            NativeGPUResource& native_resource,
            ResourceBinder& resource_binder,
            RenderHandleMapper& handle_mapper) noexcept;
        [[nodiscard]] foundation::Result<types::RenderHandle, platform::RenderError> make_view(
            const types::RenderHandle& image_handle,
            const types::ImageViewDescription& description);

      private:
        [[nodiscard]] foundation::Result<types::RenderHandle, platform::RenderError>
        make_render_target_view(const types::ResourceHandles image_index,
            const types::ImageViewDescription& description);
        [[nodiscard]] foundation::Result<types::RenderHandle, platform::RenderError>
        make_depth_stencil_view(const types::ResourceHandles image_index,
            const types::ImageViewDescription& description);
        [[nodiscard]] foundation::Result<types::RenderHandle, platform::RenderError>
        make_shader_resource_view(const types::ResourceHandles image_index,
            const types::ImageViewDescription& description);
        [[nodiscard]] foundation::Result<types::RenderHandle, platform::RenderError>
        make_unordered_access_view(const types::ResourceHandles image_index,
            const types::ImageViewDescription& description);
        [[nodiscard]] foundation::Result<types::RenderHandle, platform::RenderError>
        set_configurable_view(
            types::RenderHandle render_handle, types::HandleId configurable_index);
    };
} // namespace enishi::renderer::directx
