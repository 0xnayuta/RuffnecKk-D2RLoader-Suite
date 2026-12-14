#pragma once

#include "../config.hpp"

#include <cstddef>
#include <string_view>

namespace RuffnecKk::BaseTierTooltip {

// 地面标签是单行文本，后缀紧贴标签末尾：角斗短剑 → 角斗短剑 [扩展级]。
// 缓冲区由 D2RLoader 提供且有明确上限，因此必须先算长度再写，超出即放弃。
//
// 返回写入的字节数（不含结尾 null）；标签不可改或放不下时返回 0，调用方保持不变。
[[nodiscard]] auto BuildGroundLabel(const Configuration& config, BaseTier tier, UiLanguage language,
    std::string_view currentLabel, char* replacement, std::size_t capacity) noexcept -> std::size_t;

} // namespace RuffnecKk::BaseTierTooltip
