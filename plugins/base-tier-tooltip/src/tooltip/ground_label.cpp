#include "ground_label.hpp"

#include <cstring>

namespace RuffnecKk::BaseTierTooltip {
namespace {

constexpr char SuffixOpen[] = " [";
constexpr char SuffixClose[] = "]";

// 与地面标签保持一致的短标签；完整标签在地面上过长，会与掉落过滤插件重叠。
auto LabelFor(UiLanguage language, BaseTier tier) noexcept -> std::string_view {
    const auto* label = TierShortLabel(language, tier);
    return label != nullptr ? std::string_view(label) : std::string_view{};
}

} // namespace

auto BuildGroundLabel(const Configuration& config, BaseTier tier, UiLanguage language,
    std::string_view currentLabel, char* replacement, std::size_t capacity) noexcept -> std::size_t {
    if (replacement == nullptr || capacity == 0) return 0;
    if (!config.showOnGround) return 0;

    bool visible{};
    switch (tier) {
    case BaseTier::Normal: visible = config.showNormal; break;
    case BaseTier::Exceptional: visible = config.showExceptional; break;
    case BaseTier::Elite: visible = config.showElite; break;
    default: return 0;
    }
    const auto label = LabelFor(language, tier);
    if (!visible || label.empty() || currentLabel.empty()) return 0;

    const std::size_t required = currentLabel.size() + std::size(SuffixOpen) - 1
        + label.size() + std::size(SuffixClose) - 1;
    // capacity 含结尾 null。
    if (required + 1 > capacity) return 0;

    auto* cursor = replacement;
    std::memcpy(cursor, currentLabel.data(), currentLabel.size());
    cursor += currentLabel.size();
    std::memcpy(cursor, SuffixOpen, std::size(SuffixOpen) - 1);
    cursor += std::size(SuffixOpen) - 1;
    std::memcpy(cursor, label.data(), label.size());
    cursor += label.size();
    std::memcpy(cursor, SuffixClose, std::size(SuffixClose) - 1);
    cursor += std::size(SuffixClose) - 1;
    *cursor = '\0';
    return required;
}

} // namespace RuffnecKk::BaseTierTooltip
