#include "base_tier.hpp"

// 生成文件。修改规则请改 tools/generate_base_tier_map.py，不要手改。
#include "generated/base_tier_map.generated.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace RuffnecKk::BaseTierTooltip {
namespace {

using Entry = Generated::BaseTierEntry;

// 生成器按数值升序输出；这里用静态断言守住这一点，二分查找才能成立。
// 按内存字节比较（strcmp 语义），与生成器的排序键一致，不受字节序影响。
constexpr auto BytesOf(std::uint32_t code, std::size_t index) noexcept -> char {
    return static_cast<char>((code >> (8 * index)) & 0xFFU);
}

constexpr auto Sorted() noexcept -> bool {
    for (std::size_t i = 1; i < std::size(Generated::BaseTierMap); ++i) {
        const auto previous = Generated::BaseTierMap[i - 1].packedCode;
        const auto current = Generated::BaseTierMap[i].packedCode;
        for (std::size_t byte = 0; byte < 4; ++byte) {
            if (BytesOf(previous, byte) != BytesOf(current, byte)) {
                if (BytesOf(previous, byte) > BytesOf(current, byte)) return false;
                break;
            }
        }
    }
    return true;
}

static_assert(Sorted(), "BaseTierMap must be strictly ascending by packed byte order");

} // namespace

auto LookupTier(std::uint32_t packedCode) noexcept -> std::optional<BaseTier> {
    const auto* begin = std::begin(Generated::BaseTierMap);
    const auto* end = std::end(Generated::BaseTierMap);
    const auto found = std::lower_bound(begin, end, packedCode, [](const Entry& entry, std::uint32_t code) {
        return std::memcmp(&entry.packedCode, &code, sizeof(code)) < 0;
    });
    if (found == end || found->packedCode != packedCode) return std::nullopt;
    return found->tier;
}

auto BaseTierEntryCount() noexcept -> std::size_t {
    return std::size(Generated::BaseTierMap);
}

} // namespace RuffnecKk::BaseTierTooltip
