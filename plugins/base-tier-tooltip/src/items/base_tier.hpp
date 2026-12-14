#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace RuffnecKk::BaseTierTooltip {

// 底材级别。顺序即从低到高；Unknown 只用于表示"不是武器/护甲底材"。
enum class BaseTier : std::uint8_t {
    Unknown = 0,
    Normal = 1,
    Exceptional = 2,
    Elite = 3,
};

// 游戏用四字节小端代码；不足四字节的以空格（0x20）补齐，与 policy 中 PackItemCode 一致。
constexpr auto PackCode(std::string_view code) noexcept -> std::uint32_t {
    std::uint32_t packed = 0x20202020U;
    for (std::size_t i = 0; i < code.size() && i < 4; ++i) {
        const auto shift = static_cast<std::uint32_t>(i * 8);
        packed = (packed & ~(0xffU << shift))
            | (static_cast<std::uint32_t>(static_cast<unsigned char>(code[i])) << shift);
    }
    return packed;
}

// 由生成器从游戏表产出的映射；未收录返回 nullopt，调用方不应猜测等级。
[[nodiscard]] auto LookupTier(std::uint32_t packedCode) noexcept -> std::optional<BaseTier>;

// 仅供诊断：已收录的代码数量。
[[nodiscard]] auto BaseTierEntryCount() noexcept -> std::size_t;

} // namespace RuffnecKk::BaseTierTooltip
