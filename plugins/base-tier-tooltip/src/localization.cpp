#include "localization.hpp"

#include <array>

namespace RuffnecKk::BaseTierTooltip {
namespace {

// 指纹来自 D2R 的 ItemStats1h（装备防御行）。与 MapSense 使用同一组文本，
// 因为二者都只依赖游戏自身的翻译，不依赖插件私有字符串。
constexpr std::array Fingerprints{
    LanguageFingerprint{"Defense: %d", UiLanguage::English},
    LanguageFingerprint{"防禦：%d", UiLanguage::TraditionalChinese},
    LanguageFingerprint{"Verteidigung: %d", UiLanguage::German},
    LanguageFingerprint{"Defensa: %d", UiLanguage::Spanish},
    LanguageFingerprint{"Défense : %d", UiLanguage::French},
    LanguageFingerprint{"Difesa: %d", UiLanguage::Italian},
    LanguageFingerprint{"방어력: %d", UiLanguage::Korean},
    LanguageFingerprint{"Obrona: %d", UiLanguage::Polish},
    LanguageFingerprint{"防御力: %d", UiLanguage::Japanese},
    LanguageFingerprint{"Defesa: %d", UiLanguage::BrazilianPortuguese},
    LanguageFingerprint{"Защита: %d", UiLanguage::Russian},
    LanguageFingerprint{"防御: %d", UiLanguage::SimplifiedChinese},
};

constexpr std::array<std::string_view, UiLanguageCount> LanguageCodes{
    "enUS", "zhTW", "deDE", "esES", "frFR", "itIT",
    "koKR", "plPL", "jaJP", "ptBR", "ruRU", "zhCN",
};

// [BaseTier - 1][语言]；BaseTier::Unknown 永远没有文本。
constexpr const char* NoTier = nullptr;
using TierRow = std::array<const char*, UiLanguageCount>;

// 顺序：English, zhTW, deDE, esES, frFR, itIT, koKR, plPL, jaJP, ptBR, ruRU, zhCN
constexpr TierRow NormalFull{
    "Base tier: Normal", "底材級別：普通級", "Grundstufe: Normal", "Nivel base: normal",
    "Palier de base : normal", "Livello base: normale", "기본 등급: 일반",
    "Poziom bazowy: zwykły", "ベース階層: 通常", "Nível base: normal",
    "Базовый уровень: обычный", "底材级别：普通级",
};
constexpr TierRow ExceptionalFull{
    "Base tier: Exceptional", "底材級別：擴展級", "Grundstufe: Exzellent", "Nivel base: excepcional",
    "Palier de base : exceptionnel", "Livello base: eccezionale", "기본 등급: 확장",
    "Poziom bazowy: wyjątkowy", "ベース階層: エクセプショナル", "Nível base: excepcional",
    "Базовый уровень: исключительный", "底材级别：扩展级",
};
constexpr TierRow EliteFull{
    "Base tier: Elite", "底材級別：精華級", "Grundstufe: Elite", "Nivel base: élite",
    "Palier de base : élite", "Livello base: élite", "기본 등급: 정예",
    "Poziom bazowy: elitarny", "ベース階層: エリート", "Nível base: elite",
    "Базовый уровень: элитный", "底材级别：精华级",
};

constexpr TierRow NormalShort{"Normal", "普通", "Normal", "Normal", "Normal", "Normale", "일반", "Zwykły", "通常", "Normal", "Обычный", "普通"};
constexpr TierRow ExceptionalShort{"Exceptional", "擴展", "Exzellent", "Excepcional", "Exceptionnel", "Eccezionale", "확장", "Wyjątkowy", "エクセプショナル", "Excepcional", "Исключительный", "扩展"};
constexpr TierRow EliteShort{"Elite", "精華", "Elite", "Élite", "Élite", "Élite", "정예", "Elitarny", "エリート", "Elite", "Элитный", "精华"};

constexpr auto Index(UiLanguage language) noexcept -> std::size_t {
    const auto index = static_cast<std::size_t>(language);
    return index < UiLanguageCount ? index : 0U;
}

constexpr auto RowFor(BaseTier tier, const TierRow& normal, const TierRow& exceptional, const TierRow& elite) noexcept
    -> const TierRow& {
    switch (tier) {
    case BaseTier::Normal: return normal;
    case BaseTier::Exceptional: return exceptional;
    case BaseTier::Elite: return elite;
    default: return normal;
    }
}

} // namespace

auto LanguageFingerprints() noexcept -> const LanguageFingerprint* {
    return Fingerprints.data();
}

auto LanguageFingerprintCount() noexcept -> std::size_t {
    return Fingerprints.size();
}

auto DetectLanguage(std::string_view defenseFormat) noexcept -> std::optional<UiLanguage> {
    for (const auto& fingerprint : Fingerprints) {
        if (fingerprint.text == defenseFormat) return fingerprint.language;
    }
    return std::nullopt;
}

auto ParseLanguageCode(std::string_view code) noexcept -> std::optional<UiLanguage> {
    for (std::size_t index = 0; index < UiLanguageCount; ++index) {
        if (LanguageCodes[index] == code) return static_cast<UiLanguage>(index);
    }
    // esMX 与 esES 共用西语文本；ptBR 之外不接受其它葡语写法。
    if (code == "esMX") return UiLanguage::Spanish;
    return std::nullopt;
}

auto LanguageCode(UiLanguage language) noexcept -> std::string_view {
    return LanguageCodes[Index(language)];
}

auto TierLabel(UiLanguage language, BaseTier tier) noexcept -> const char* {
    if (tier == BaseTier::Unknown) return NoTier;
    return RowFor(tier, NormalFull, ExceptionalFull, EliteFull)[Index(language)];
}

auto TierShortLabel(UiLanguage language, BaseTier tier) noexcept -> const char* {
    if (tier == BaseTier::Unknown) return NoTier;
    const auto* const localized = RowFor(tier, NormalShort, ExceptionalShort, EliteShort)[Index(language)];
    // 英文列永远存在，用作兜底，避免非英文列缺译文时整行消失。
    return localized != nullptr ? localized : RowFor(tier, NormalShort, ExceptionalShort, EliteShort)[0];
}

} // namespace RuffnecKk::BaseTierTooltip
