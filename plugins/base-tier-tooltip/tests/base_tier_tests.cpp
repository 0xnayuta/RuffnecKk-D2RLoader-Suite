// P2 单元测试：底材级别映射、配置解析、文本生成。
// 不加载 D2R，也不读写游戏目录。

#include "config.hpp"
#include "items/base_tier.hpp"
#include "localization.hpp"
#include "tooltip/ground_label.hpp"
#include "tooltip/suffix.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace {

int Failures{};

// 只接受合法 UTF-8，避免表里出现 Windows-1252 或截断的多字节序列。
auto Utf8WellFormed(const char* text) -> bool {
    if (text == nullptr) return false;
    std::size_t index{};
    const auto* bytes = reinterpret_cast<const unsigned char*>(text);
    while (bytes[index] != 0) {
        const auto first = bytes[index];
        std::size_t continuation{};
        std::uint32_t value{};
        std::uint32_t minimum{};
        if (first < 0x80U) { ++index; continue; }
        if ((first & 0xE0U) == 0xC0U) { continuation = 1; value = first & 0x1FU; minimum = 0x80U; }
        else if ((first & 0xF0U) == 0xE0U) { continuation = 2; value = first & 0x0FU; minimum = 0x800U; }
        else if ((first & 0xF8U) == 0xF0U) { continuation = 3; value = first & 0x07U; minimum = 0x10000U; }
        else return false;
        for (std::size_t part = 1; part <= continuation; ++part) {
            const auto byte = bytes[index + part];
            if (byte == 0 || (byte & 0xC0U) != 0x80U) return false;
            value = (value << 6U) | (byte & 0x3FU);
        }
        if (value < minimum || value > 0x10FFFFU || (value >= 0xD800U && value <= 0xDFFFU)) return false;
        index += continuation + 1;
    }
    return true;
}

void Check(bool condition, const char* what) {
    if (condition) return;
    ++Failures;
    std::fprintf(stderr, "FAIL: %s\n", what);
}

void ExpectTier(std::string_view code, RuffnecKk::BaseTierTooltip::BaseTier expected) {
    using namespace RuffnecKk::BaseTierTooltip;
    const auto actual = LookupTier(PackCode(code));
    char message[96]{};
    std::snprintf(message, sizeof(message), "%s should be tier %d", std::string(code).c_str(),
        static_cast<int>(expected));
    Check(actual.has_value() && *actual == expected, message);
}

} // namespace

int main(int argc, char** argv) {
    using namespace RuffnecKk::BaseTierTooltip;

    // 底材级别：Normal / Exceptional / Elite 三条升级链各取一段。
    ExpectTier("ssd", BaseTier::Normal);        // Short Sword
    ExpectTier("9ss", BaseTier::Exceptional);   // Gladius
    ExpectTier("7ss", BaseTier::Elite);         // Falcata
    ExpectTier("qui", BaseTier::Normal);        // Quilted Armor
    ExpectTier("xtp", BaseTier::Exceptional);   // Mage Plate
    ExpectTier("uui", BaseTier::Elite);         // Dusk Shroud
    ExpectTier("fla", BaseTier::Normal);        // 非战士类武器，仍是普通级底材
    ExpectTier("qf1", BaseTier::Normal);        // 任务物品：行自身代码
    ExpectTier("hax", BaseTier::Normal);        // Hand Axe 行自身代码

    // 非底材物品不得命中。
    Check(!LookupTier(PackCode("hp1")).has_value(), "hp1 must be unknown");
    Check(!LookupTier(PackCode("r01")).has_value(), "r01 must be unknown");
    Check(!LookupTier(PackCode("zzz")).has_value(), "zzz must be unknown");
    Check(!LookupTier(0).has_value(), "zero code must be unknown");

    // 生成表必须非空且覆盖武器与护甲。
    Check(BaseTierEntryCount() > 500, "generated map must cover the real tables");

    // 语言指纹：每种语言恰好命中一条，未知文本不得被当作英文。
    Check(LanguageFingerprintCount() == UiLanguageCount, "one fingerprint per language");
    Check(DetectLanguage("Defense: %d") == UiLanguage::English, "enUS fingerprint");
    Check(DetectLanguage("防禦：%d") == UiLanguage::TraditionalChinese, "zhTW fingerprint");
    Check(DetectLanguage("防御: %d") == UiLanguage::SimplifiedChinese, "zhCN fingerprint");
    Check(DetectLanguage("Verteidigung: %d") == UiLanguage::German, "deDE fingerprint");
    Check(DetectLanguage("Защита: %d") == UiLanguage::Russian, "ruRU fingerprint");
    // 早期回显键名、空串、大小写差异都不得命中。
    Check(!DetectLanguage("ItemStats1h").has_value(), "key echo must not resolve");
    Check(!DetectLanguage("").has_value(), "empty text must not resolve");
    Check(!DetectLanguage("defense: %d").has_value(), "case change must not resolve");

    // 语言代码往返，并且 esMX 归入西语。
    for (std::size_t index = 0; index < UiLanguageCount; ++index) {
        const auto language = static_cast<UiLanguage>(index);
        const auto roundTrip = ParseLanguageCode(LanguageCode(language));
        Check(roundTrip.has_value() && *roundTrip == language, "language code round trip");
    }
    Check(ParseLanguageCode("esMX") == UiLanguage::Spanish, "esMX maps to Spanish");
    Check(!ParseLanguageCode("xxXX").has_value(), "unknown language code rejected");
    Check(!ParseLanguageCode("auto").has_value(), "auto is not a language code");

    // 文本表：每格非空、UTF-8 合法、简体中文与繁体中文互不相同。
    for (std::size_t index = 0; index < UiLanguageCount; ++index) {
        const auto language = static_cast<UiLanguage>(index);
        for (const auto tier : {BaseTier::Normal, BaseTier::Exceptional, BaseTier::Elite}) {
            const char* full = TierLabel(language, tier);
            const char* shortForm = TierShortLabel(language, tier);
            Check(full != nullptr && full[0] != '\0', "full label present");
            Check(shortForm != nullptr && shortForm[0] != '\0', "short label present");
            Check(Utf8WellFormed(full) && Utf8WellFormed(shortForm), "labels are valid UTF-8");
        }
    }
    Check(std::strcmp(TierLabel(UiLanguage::SimplifiedChinese, BaseTier::Elite), "底材级别：精华级") == 0,
        "zhCN elite text");
    Check(std::strcmp(TierLabel(UiLanguage::English, BaseTier::Exceptional), "Base tier: Exceptional") == 0,
        "enUS exceptional text");
    Check(std::strcmp(TierLabel(UiLanguage::TraditionalChinese, BaseTier::Normal), "底材級別：普通級") == 0,
        "zhTW normal text");
    Check(TierLabel(UiLanguage::English, BaseTier::Unknown) == nullptr, "unknown tier has no label");

    // 配置：直接读随包发布的 TOML，防止源码默认值与文件漂移。
    Configuration config{};
    std::string error;
    if (argc < 2) {
        std::fprintf(stderr, "usage: <config.toml>\n");
        return 2;
    }
    FILE* file = nullptr;
    if (fopen_s(&file, argv[1], "rb") != 0 || file == nullptr) {
        std::fprintf(stderr, "cannot open %s\n", argv[1]);
        return 2;
    }
    std::string shipped;
    char chunk[4096];
    size_t read{};
    while ((read = fread(chunk, 1, sizeof(chunk), file)) != 0) shipped.append(chunk, read);
    fclose(file);

    Configuration fileConfig{};
    std::string fileError;
    if (!ParseConfiguration(shipped, fileConfig, fileError)) {
        std::fprintf(stderr, "shipped config rejected: %s\n", fileError.c_str());
        return 1;
    }
    Check(fileConfig.enabled && fileConfig.style == Style::Full, "shipped config: enabled and full style");
    Check(fileConfig.mode == DisplayMode::SeparateLine, "shipped config: separate line by default");
    Check(fileConfig.showNormal && fileConfig.showExceptional && fileConfig.showElite,
        "shipped config: all tiers visible");
    Check(!fileConfig.language.has_value(), "shipped config: language follows the client");
    Check(!fileConfig.diagnostics, "shipped config: diagnostics off");
    Check(!fileConfig.showOnGround, "shipped config: ground labels off");

    constexpr std::string_view inlineDefaults = R"toml(
[base_tier_tooltip]
enabled = true

[display]
style = "full"
show_normal = true
show_exceptional = true
show_elite = true

[diagnostics]
enabled = false
)toml";
    Check(ParseConfiguration(inlineDefaults, config, error), "inline defaults must parse");
    Check(config.enabled && config.style == Style::Full, "defaults: enabled and full style");
    Check(config.showNormal && config.showExceptional && config.showElite, "default visibility");
    Check(!config.showOnGround, "default ground labels off");
    Configuration groundOn{};
    Check(ParseConfiguration("[display]\nshow_on_ground = true\n", groundOn, error), "show_on_ground parses");
    Check(groundOn.showOnGround, "show_on_ground selected");
    Configuration badGround{};
    Check(!ParseConfiguration("[display]\nshow_on_ground = yes\n", badGround, error),
        "bad show_on_ground rejected");
    Check(!config.diagnostics, "diagnostics default off");

    // 配置：显式关闭、短样式、隐藏某些级别。
    Configuration shortConfig{};
    constexpr std::string_view custom = R"toml(
[base_tier_tooltip]
enabled = false
[display]
style = "short"
show_normal = false
)toml";
    Check(ParseConfiguration(custom, shortConfig, error), "custom config must parse");
    Check(!shortConfig.enabled, "enabled = false");
    Check(shortConfig.style == Style::Short, "style = short");
    Check(!shortConfig.showNormal, "show_normal = false");
    Check(!shortConfig.language.has_value(), "language defaults to auto");
    Check(shortConfig.showExceptional, "untouched key keeps default");

    // 配置：未知键、未知表、非法值必须报错。
    Configuration rejected{};
    Check(!ParseConfiguration("[display]\ncolour = \"red\"\n", rejected, error), "unknown key rejected");
    Check(!ParseConfiguration("[bogus]\nx = 1\n", rejected, error), "unknown table rejected");
    Check(!ParseConfiguration("[display]\nstyle = \"fancy\"\n", rejected, error), "bad style rejected");
    Check(!ParseConfiguration("[display]\nshow_elite = maybe\n", rejected, error), "bad bool rejected");
    Check(!ParseConfiguration("[display]\nlanguage = \"xxXX\"\n", rejected, error), "bad language rejected");
    Configuration pinned{};
    Check(ParseConfiguration("[display]\nlanguage = \"deDE\"\n", pinned, error), "explicit language parses");
    Check(!ParseConfiguration("[display]\ndisplay_mode = \"inline\"\n", rejected, error), "bad display_mode rejected");
    Configuration suffixMode{};
    Check(ParseConfiguration("[display]\ndisplay_mode = \"name_suffix\"\n", suffixMode, error),
        "name_suffix parses");
    Check(suffixMode.mode == DisplayMode::NameSuffix, "name_suffix mode selected");
    // placement 已移除；旧配置里的该键必须被拒绝，而不是被静默忽略。
    Configuration stale{};
    Check(!ParseConfiguration("[display]\nplacement = \"description_bottom\"\n", stale, error),
        "removed placement key rejected");
    Check(pinned.language.has_value() && *pinned.language == UiLanguage::German, "explicit language is German");

    // 文本生成：完整与短样式，隐藏后返回空。
    char buffer[64]{};
    Check(BuildTooltipText(config, BaseTier::Exceptional, UiLanguage::SimplifiedChinese, buffer, sizeof(buffer)) != nullptr
        && std::strcmp(buffer, "底材级别：扩展级") == 0, "full exceptional text");
    shortConfig.showExceptional = true;
    Check(BuildTooltipText(shortConfig, BaseTier::Elite, UiLanguage::German, buffer, sizeof(buffer)) != nullptr
        && std::strcmp(buffer, "Elite") == 0, "short elite text in German");
    Check(BuildTooltipText(shortConfig, BaseTier::Elite, UiLanguage::SimplifiedChinese, buffer, sizeof(buffer)) != nullptr
        && std::strcmp(buffer, "精华") == 0, "short elite text in zhCN");
    Check(BuildTooltipText(shortConfig, BaseTier::Normal, UiLanguage::English, buffer, sizeof(buffer)) == nullptr,
        "hidden normal tier yields no text");
    char tiny[4]{};
    Check(BuildTooltipText(config, BaseTier::Elite, UiLanguage::English, tiny, sizeof(tiny)) == nullptr,
        "undersized buffer yields no text");

    // 名称后缀：Body 按原生存储顺序传递，名称在最后一行（游戏自下而上渲染）。
    std::string replaced;
    // 典型多行正文：属性在上，名称在最后。
    Check(AppendNameSuffix("单手伤害：8 - 22\n需要等级：18\n角斗短剑 (36)", " [扩展级]", replaced)
        && replaced == "单手伤害：8 - 22\n需要等级：18\n角斗短剑 (36) [扩展级]", "suffix on stored last line");
    // 组行（镶孔）在名称之上，不得被当作名称行。
    Check(AppendNameSuffix("耐久度：18 / 24\n镶孔 (2)\n角斗短剑 (36)", " [扩展级]", replaced)
        && replaced == "耐久度：18 / 24\n镶孔 (2)\n角斗短剑 (36) [扩展级]", "socket line is not the name");
    // 行尾带颜色的渲染行在名称行内，整行保留。
    Check(AppendNameSuffix("防御：100\n\xc3\xbf" "c3超强 皇冠", " [精英]", replaced)
        && replaced == "防御：100\n\xc3\xbf" "c3超强 皇冠 [精英]", "color marker preserved");
    // 单行正文（药水）：没有属性行，整行即名称。
    Check(AppendNameSuffix("超级法力药水", " [普通]", replaced)
        && replaced == "超级法力药水 [普通]", "suffix on single-line body");
    // 行尾空白不参与插入位置。
    Check(AppendNameSuffix("防御：421\nDusk Shroud  ", " [Elite]", replaced)
        && replaced == "防御：421\nDusk Shroud [Elite]", "trailing spaces trimmed");
    // 末行是属性行时拒绝改写，而不是把后缀贴到属性后面。
    Check(!AppendNameSuffix("角斗短剑 (36)\n需要等级：18", " [扩展级]", replaced),
        "stat line as last line is rejected");
    Check(!AppendNameSuffix("", " [精英]", replaced), "empty body rejected");
    Check(!AppendNameSuffix("角斗短剑", "", replaced), "empty suffix rejected");
    Check(!AppendNameSuffix("防御：100\n", " [精英]", replaced), "trailing blank line rejected");

    // 独立行插入：视觉上紧贴名称下方 = 存储顺序中排在名称行之前。
    {
        // 存储 [耐久, 伤害, 名称] → 视觉 [名称, 伤害, 耐久]；插入后视觉 [名称, 底材级别, 伤害, 耐久]。
        Check(InsertLineBeforeName("耐久度：18 / 24\n单手伤害：8 - 22\n角斗短剑 (36)",
                "底材级别：扩展级", replaced)
            && replaced == "耐久度：18 / 24\n单手伤害：8 - 22\n底材级别：扩展级\n角斗短剑 (36)",
            "insert line before name");

        // 单行正文（药水）：插入后视觉为 [名称, 底材级别]。
        Check(InsertLineBeforeName("超级法力药水", "底材级别：普通级", replaced)
            && replaced == "底材级别：普通级\n超级法力药水", "insert line on single-line body");

        // 幂等：正文已含该行时不得再插一次。
        Check(!InsertLineBeforeName("伤害：1\n底材级别：扩展级\n角斗短剑", "底材级别：扩展级", replaced),
            "insert line is idempotent");

        // 末行是属性行时拒绝，避免把行插到属性中间。
        Check(!InsertLineBeforeName("角斗短剑 (36)\n需要等级：18", "底材级别：扩展级", replaced),
            "insert line rejects stat last line");
        Check(!InsertLineBeforeName("伤害：1\n", "底材级别：扩展级", replaced),
            "insert line rejects blank last line");
        Check(!InsertLineBeforeName("", "底材级别：扩展级", replaced), "insert line rejects empty body");
        Check(!InsertLineBeforeName("角斗短剑", "", replaced), "insert line rejects empty line");

        // 颜色标记保留。
        Check(InsertLineBeforeName("防御：100\n\xc3\xbf" "c3超强 皇冠", "底材级别：精英级", replaced)
            && replaced == "防御：100\n底材级别：精英级\n\xc3\xbf" "c3超强 皇冠", "insert keeps color marker");
    }

    // 地面标签：单行拼接，容量为 D2RLoader 给的 124 字节（含结尾 null）。
    {
        char out[124]{};
        Configuration ground = config;
        ground.showOnGround = false;
        Check(BuildGroundLabel(ground, BaseTier::Exceptional, UiLanguage::SimplifiedChinese,
            "角斗短剑", out, sizeof(out)) == 0, "ground label off by default");

        ground.showOnGround = true;
        const auto written = BuildGroundLabel(ground, BaseTier::Exceptional, UiLanguage::SimplifiedChinese,
            "角斗短剑", out, sizeof(out));
        Check(written == std::strlen("角斗短剑 [扩展]")
            && std::strcmp(out, "角斗短剑 [扩展]") == 0, "ground label appended");

        const auto english = BuildGroundLabel(ground, BaseTier::Elite, UiLanguage::English,
            "Falcata", out, sizeof(out));
        Check(english == std::strlen("Falcata [Elite]")
            && std::strcmp(out, "Falcata [Elite]") == 0, "ground label english");

        // 隐藏级别不输出。
        Configuration hidden = ground;
        hidden.showElite = false;
        Check(BuildGroundLabel(hidden, BaseTier::Elite, UiLanguage::English,
            "Falcata", out, sizeof(out)) == 0, "ground label respects visibility");

        // 未知级别不输出。
        Check(BuildGroundLabel(ground, BaseTier::Unknown, UiLanguage::English,
            "Falcata", out, sizeof(out)) == 0, "ground label skips unknown tier");

        // 容量边界：刚放得下则成功，差一字节则整体放弃，绝不截断。
        constexpr std::string_view longest = "abcd";
        char tight[sizeof("abcd [Elite]")]{};   // 12 字节 + null = 13
        Check(BuildGroundLabel(ground, BaseTier::Elite, UiLanguage::English,
            longest, tight, sizeof(tight)) == 12, "ground label fits exactly");
        char oneShort[sizeof("abcd [Elite]") - 1]{};
        Check(BuildGroundLabel(ground, BaseTier::Elite, UiLanguage::English,
            longest, oneShort, sizeof(oneShort)) == 0, "ground label rejects overflow");

        // 空标签与空缓冲区。
        Check(BuildGroundLabel(ground, BaseTier::Elite, UiLanguage::English,
            "", out, sizeof(out)) == 0, "ground label rejects empty current label");
        Check(BuildGroundLabel(ground, BaseTier::Elite, UiLanguage::English,
            "Falcata", nullptr, sizeof(out)) == 0, "ground label rejects null buffer");
    }

    if (Failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", Failures);
        return 1;
    }
    std::printf("base-tier-tooltip unit: ok\n");
    return 0;
}
