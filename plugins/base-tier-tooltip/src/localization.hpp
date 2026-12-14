#pragma once

#include "items/base_tier.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace RuffnecKk::BaseTierTooltip {

enum class UiLanguage : std::uint8_t {
    English,
    TraditionalChinese,
    German,
    Spanish,
    French,
    Italian,
    Korean,
    Polish,
    Japanese,
    BrazilianPortuguese,
    Russian,
    SimplifiedChinese,
    Count,
};

inline constexpr std::size_t UiLanguageCount = static_cast<std::size_t>(UiLanguage::Count);

// 用 D2R 自己的翻译文本识别客户端语言。ItemStats1h 是装备的"防御: %d"格式串，
// 每种语言的译文唯一，因此可以在不读任何游戏内部状态的前提下判定。
struct LanguageFingerprint {
    std::string_view text;
    UiLanguage language;
};

[[nodiscard]] auto LanguageFingerprints() noexcept -> const LanguageFingerprint*;
[[nodiscard]] auto LanguageFingerprintCount() noexcept -> std::size_t;

// 未知文本返回 nullopt；调用方必须保留上一次已知语言，而不是假设英文。
[[nodiscard]] auto DetectLanguage(std::string_view defenseFormat) noexcept -> std::optional<UiLanguage>;

// 配置里可写的语言代码，例如 zhCN / enUS。
[[nodiscard]] auto ParseLanguageCode(std::string_view code) noexcept -> std::optional<UiLanguage>;
[[nodiscard]] auto LanguageCode(UiLanguage language) noexcept -> std::string_view;

// 返回该语言下的完整文本，例如 "底材级别：扩展级"。
[[nodiscard]] auto TierLabel(UiLanguage language, BaseTier tier) noexcept -> const char*;
// 该语言的简短文本，例如 "Exceptional"；翻译缺失时回退英文。
[[nodiscard]] auto TierShortLabel(UiLanguage language, BaseTier tier) noexcept -> const char*;

} // namespace RuffnecKk::BaseTierTooltip
