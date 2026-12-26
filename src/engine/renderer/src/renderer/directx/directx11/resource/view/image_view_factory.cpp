#include "image_view_factory.h"
#include "../../d3d11_converter.h"
#include "depth_stencil_view.h"
#include "render_target_view.h"
#include "shader_resource_view.h"
#include "unordered_access_view.h"
#include <format>

namespace enishi::renderer::directx {
    ImageViewFactory::ImageViewFactory(const ID3D11Context* context,
        NativeGPUResource& native_resource,
        ResourceBinder& resource_binder,
        RenderHandleMapper& handle_mapper) noexcept
        : context(context)
        , native_resource(native_resource)
        , resource_binder(resource_binder)
        , handle_mapper(handle_mapper) {
    }

    foundation::Result<types::RenderHandle, platform::RenderError> ImageViewFactory::make_view(
        const types::RenderHandle& image_handle, const types::ImageViewDescription& description) {
        // テクスチャから
        auto opt_index = this->handle_mapper.get(image_handle);
        if (opt_index.is_none()) {
            return foundation::Error(
                platform::RenderError::MakeError, "イメージが見つかりませんでした");
        }
        const auto& index = opt_index.unwrap();

        switch (description.type) {
            case types::ImageViewType::DepthStencil:
                return this->make_depth_stencil_view(index, description);
            case types::ImageViewType::RenderTarget:
                return this->make_render_target_view(index, description);
            case types::ImageViewType::ShaderResource:
                return this->make_shader_resource_view(index, description);
            case types::ImageViewType::UnorderedAccess:
                return this->make_unordered_access_view(index, description);
            default:
                break;
        }

        return foundation::Error(
            platform::RenderError::MakeError, "対応していないフォーマットです");
    }

    foundation::Result<types::RenderHandle, platform::RenderError>
    ImageViewFactory::make_render_target_view(
        const types::ResourceHandles image_index, const types::ImageViewDescription& description) {
        const auto texture_accessor = this->native_resource.get_native_texture_accessor();
        const auto opt_texture = texture_accessor->get_native_texture_2d(image_index.resource);
        if (opt_texture.is_none()) {
            return foundation::Error(
                platform::RenderError::MakeError, "イメージが見つかりませんでした");
        }
        const auto& texture = opt_texture.unwrap();

        // RenderTargetViewの作成
        const auto [resource_handle, rtv] =
            this->native_resource.get_native_view_accessor()->make_native_render_target_view();
        const auto device = this->context->get_device();
        const HRESULT hr =
            device->CreateRenderTargetView(texture.Get(), nullptr, rtv.GetAddressOf());
        if (FAILED(hr)) {
            return foundation::Error(
                platform::RenderError::MakeError, "レンダーターゲットの作成に失敗しました")
                .add_message(std::format("HRESULT {:#x}", static_cast<std::uint32_t>(hr)));
        }

        // バインド時のパラメータ用
        const auto [binding_index, binding] = this->resource_binder.make_view_binding();
        binding.parameter = types::RenderTargetParameter{};

        const auto render_handle = this->handle_mapper.make(types::RenderHandleType::View,
            types::ResourceHandles{
                .resource = resource_handle,
                .binding = binding_index,
            });

        // 外部変更用のビューの作成
        const auto configurable_index =
            this->native_resource.get_view_accessor()->make_render_target_view(resource_handle,
                std::make_shared<D3D11RenderTargetView>(render_handle, description));
        return this->set_configurable_view(render_handle, configurable_index);
    }

    foundation::Result<types::RenderHandle, platform::RenderError>
    ImageViewFactory::make_depth_stencil_view(
        const types::ResourceHandles image_index, const types::ImageViewDescription& description) {
        const auto texture_accessor = this->native_resource.get_native_texture_accessor();
        const auto opt_texture = texture_accessor->get_native_texture_2d(image_index.resource);
        if (opt_texture.is_none()) {
            return foundation::Error(
                platform::RenderError::MakeError, "イメージが見つかりませんでした");
        }
        const auto& texture = opt_texture.unwrap();

        // DepthStencilViewの作成
        const auto [resource_handle, dsv] =
            this->native_resource.get_native_view_accessor()->make_native_depth_stencil_view();
        const auto device = this->context->get_device();
        D3D11_DEPTH_STENCIL_VIEW_DESC view_desc{};
        view_desc.Format = D3D11Converter::to_dxgi_format(description.format);
        view_desc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        view_desc.Texture2D.MipSlice = description.base_mip_level;
        D3D11_TEXTURE2D_DESC texture_desc{};
        texture->GetDesc(&texture_desc);
        const auto* explicit_desc =
            texture_desc.Format == DXGI_FORMAT_R32_TYPELESS ? &view_desc : nullptr;
        const HRESULT hr =
            device->CreateDepthStencilView(texture.Get(), explicit_desc, dsv.GetAddressOf());
        if (FAILED(hr)) {
            return foundation::Error(
                platform::RenderError::MakeError, "深度ステンシルの作成に失敗しました")
                .add_message(std::format("HRESULT {:#x}", static_cast<std::uint32_t>(hr)));
        }

        // バインド時のパラメータ用
        const auto [binding_index, binding] = this->resource_binder.make_view_binding();
        binding.parameter = types::DepthStencilParameter{};

        const auto render_handle = this->handle_mapper.make(types::RenderHandleType::View,
            types::ResourceHandles{
                .resource = resource_handle,
                .binding = binding_index,
            });

        // 外部変更用のビューの作成
        const auto configurable_index =
            this->native_resource.get_view_accessor()->make_depth_stencil_view(resource_handle,
                std::make_shared<D3D11DepthStencilView>(render_handle, description));
        return this->set_configurable_view(render_handle, configurable_index);
    }

    foundation::Result<types::RenderHandle, platform::RenderError>
    ImageViewFactory::make_shader_resource_view(
        const types::ResourceHandles image_index, const types::ImageViewDescription& description) {
        const auto texture_accessor = this->native_resource.get_native_texture_accessor();
        const auto opt_texture = texture_accessor->get_native_texture_2d(image_index.resource);
        if (opt_texture.is_none()) {
            return foundation::Error(
                platform::RenderError::MakeError, "イメージが見つかりませんでした");
        }
        const auto& texture = opt_texture.unwrap();

        // ShaderResourceViewの作成
        const auto [resource_handle, srv] =
            this->native_resource.get_native_view_accessor()->make_native_shader_resource_view();
        const auto device = this->context->get_device();
        D3D11_SHADER_RESOURCE_VIEW_DESC depth_desc{};
        depth_desc.Format = DXGI_FORMAT_R32_FLOAT;
        depth_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        depth_desc.Texture2D.MostDetailedMip = description.base_mip_level;
        depth_desc.Texture2D.MipLevels = description.mip_Level_count;
        const auto* view_desc =
            description.format == types::ImageFormat::D32_FLOAT ? &depth_desc : nullptr;
        const HRESULT hr =
            device->CreateShaderResourceView(texture.Get(), view_desc, srv.GetAddressOf());
        if (FAILED(hr)) {
            return foundation::Error(
                platform::RenderError::MakeError, "シェーダーリソースの作成に失敗しました")
                .add_message(std::format("HRESULT {:#x}", static_cast<std::uint32_t>(hr)));
        }

        // バインド時のパラメータ用
        const auto [binding_index, binding] = this->resource_binder.make_view_binding();
        binding.parameter = types::ShaderResourceParameter{
            .target_shader = types::ShaderKind::Pixel,
            .target = description.shader_resource_slot,
        };

        const auto render_handle = this->handle_mapper.make(types::RenderHandleType::View,
            types::ResourceHandles{
                .resource = resource_handle,
                .binding = binding_index,
            });

        // 外部変更用のビューの作成
        const auto configurable_index =
            this->native_resource.get_view_accessor()->make_shader_resource_view(resource_handle,
                std::make_shared<D3D11ShaderResourceView>(render_handle, description));
        return this->set_configurable_view(render_handle, configurable_index);
    }

    foundation::Result<types::RenderHandle, platform::RenderError>
    ImageViewFactory::make_unordered_access_view(
        const types::ResourceHandles image_index, const types::ImageViewDescription& description) {
        const auto texture_accessor = this->native_resource.get_native_texture_accessor();
        const auto opt_texture = texture_accessor->get_native_texture_2d(image_index.resource);
        if (opt_texture.is_none()) {
            return foundation::Error(
                platform::RenderError::MakeError, "イメージが見つかりませんでした");
        }
        const auto& texture = opt_texture.unwrap();

        // UnorderedAccessViewの作成
        const auto [resource_handle, uav] =
            this->native_resource.get_native_view_accessor()->make_native_unordered_access_view();
        const auto device = this->context->get_device();
        const HRESULT hr =
            device->CreateUnorderedAccessView(texture.Get(), nullptr, uav.GetAddressOf());
        if (FAILED(hr)) {
            return foundation::Error(
                platform::RenderError::MakeError, "シェーダーリソースの作成に失敗しました")
                .add_message(std::format("HRESULT {:#x}", static_cast<std::uint32_t>(hr)));
        }

        // バインド時のパラメータ用
        const auto [binding_index, binding] = this->resource_binder.make_view_binding();
        binding.parameter = types::UnorderedAccessParameter{};

        const auto render_handle = this->handle_mapper.make(types::RenderHandleType::View,
            types::ResourceHandles{
                .resource = resource_handle,
                .binding = binding_index,
            });

        // 外部変更用のビューの作成
        const auto configurable_index =
            this->native_resource.get_view_accessor()->make_unordered_access_view(resource_handle,
                std::make_shared<D3D11UnorderedAccessView>(render_handle, description));
        return this->set_configurable_view(render_handle, configurable_index);
    }

    foundation::Result<types::RenderHandle, platform::RenderError>
    ImageViewFactory::set_configurable_view(
        types::RenderHandle render_handle, types::HandleId configurable_index) {
        auto opt_mapped = this->handle_mapper.get(render_handle);
        if (opt_mapped.is_none()) {
            return foundation::Error(
                platform::RenderError::MakeError, "バインド情報が見つかりませんでした");
        }
        auto& mapped = opt_mapped.unwrap_mut();
        mapped.configurable = configurable_index;

        return render_handle;
    }
} // namespace enishi::renderer::directx
