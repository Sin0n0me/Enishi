#pragma once
#include "../../../errors/errors.h"
#include "pmx_data.h"
#include <foundation/result/result.h>

namespace enishi::assets_system::pmx {
    [[nodiscard]] foundation::Result<void, AssetError> validate(const PMXData& data);
} // namespace enishi::assets_system::pmx
