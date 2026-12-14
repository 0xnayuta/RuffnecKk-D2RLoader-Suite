#pragma once

#include "items/base_tier.hpp"
#include "localization.hpp"

#include <cstddef>
#include <string>
#include <string_view>

namespace RuffnecKk::BaseTierTooltip {

enum class Style : std::uint8_t {
    Full = 0,  // 底材级别：扩展级
    Short = 1, // Exceptional
};

// 独立成行，或附加在物品名称之后。
enum class DisplayMode : std::uint8_t {
    SeparateLine = 0,
    NameSuffix = 1,
};

struct Configuration {
    bool enabled = true;
    Style style = Style::Full;
    DisplayMode mode = DisplayMode::SeparateLine;
    bool showNormal = true;
    bool showExceptional = true;
    bool showElite = true;
    bool showOnGround = false;
    bool diagnostics = false;
    // empty 表示跟随客户端 UI 语言；有值表示固定使用该语言。
    std::optional<UiLanguage> language;
};

// 只接受自身定义的键；未知键或不是 enabled=false 的配置一律视为无效，
// 由调用方回退到默认值并记录错误，避免用户在不知情时得到默认行为。
auto ParseConfiguration(std::string_view toml, Configuration& out, std::string& error) -> bool;

// 按配置与已解析语言生成写入 Tooltip 的单行文本。级别被隐藏或未知时返回 nullptr。
// language 由调用方给出，配置为 Auto 时就是当前检测到的客户端语言。
[[nodiscard]] auto BuildTooltipText(const Configuration& config, BaseTier tier, UiLanguage language,
    char* output, std::size_t capacity) noexcept -> const char*;

} // namespace RuffnecKk::BaseTierTooltip
