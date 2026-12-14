#include "config.hpp"

#include <cstring>

namespace RuffnecKk::BaseTierTooltip {
namespace {

auto Trim(std::string_view text) noexcept -> std::string_view {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

auto Unquote(std::string_view value) noexcept -> std::string_view {
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

auto ParseBool(std::string_view value, bool& out) noexcept -> bool {
    if (value == "true") { out = true; return true; }
    if (value == "false") { out = false; return true; }
    return false;
}

auto ParseMode(std::string_view value, DisplayMode& out) noexcept -> bool {
    if (value == "separate_line") { out = DisplayMode::SeparateLine; return true; }
    if (value == "name_suffix") { out = DisplayMode::NameSuffix; return true; }
    return false;
}

auto ParseStyle(std::string_view value, Style& out) noexcept -> bool {
    if (value == "full") { out = Style::Full; return true; }
    if (value == "short") { out = Style::Short; return true; }
    return false;
}

} // namespace

auto ParseConfiguration(std::string_view toml, Configuration& out, std::string& error) -> bool {
    std::string_view table;
    std::size_t lineNumber{};
    std::size_t begin{};
    while (begin <= toml.size()) {
        const auto end = toml.find('\n', begin);
        const auto raw = toml.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin);
        begin = end == std::string_view::npos ? toml.size() + 1 : end + 1;
        ++lineNumber;

        std::string_view line = Trim(raw);
        const auto comment = line.find('#');
        if (comment != std::string_view::npos) line = Trim(line.substr(0, comment));
        if (line.empty()) continue;

        if (line.front() == '[' && line.back() == ']') {
            table = Trim(line.substr(1, line.size() - 2));
            if (table != "base_tier_tooltip" && table != "display" && table != "diagnostics") {
                error = "unknown table [" + std::string(table) + "] on line " + std::to_string(lineNumber);
                return false;
            }
            continue;
        }

        const auto equals = line.find('=');
        if (equals == std::string_view::npos) {
            error = "expected key = value on line " + std::to_string(lineNumber);
            return false;
        }
        const auto key = Trim(line.substr(0, equals));
        const auto value = Unquote(Trim(line.substr(equals + 1)));

        const auto fail = [&](std::string_view expected) {
            error = "invalid value for " + std::string(key) + " on line " + std::to_string(lineNumber)
                + "; expected " + std::string(expected);
            return false;
        };

        if (table == "base_tier_tooltip") {
            if (key == "enabled") {
                if (!ParseBool(value, out.enabled)) return fail("true or false");
                continue;
            }
        } else if (table == "display") {
            if (key == "display_mode") {
                if (!ParseMode(value, out.mode)) return fail("separate_line or name_suffix");
                continue;
            }
            if (key == "style") {
                if (!ParseStyle(value, out.style)) return fail("full or short");
                continue;
            }
            if (key == "show_normal") {
                if (!ParseBool(value, out.showNormal)) return fail("true or false");
                continue;
            }
            if (key == "show_exceptional") {
                if (!ParseBool(value, out.showExceptional)) return fail("true or false");
                continue;
            }
            if (key == "show_elite") {
                if (!ParseBool(value, out.showElite)) return fail("true or false");
                continue;
            }
            if (key == "show_on_ground") {
                if (!ParseBool(value, out.showOnGround)) return fail("true or false");
                continue;
            }
            if (key == "language") {
                if (value == "auto") {
                    out.language.reset();
                    continue;
                }
                const auto language = ParseLanguageCode(value);
                if (!language) return fail("a language code such as zhCN, enUS, deDE, or auto");
                out.language = *language;
                continue;
            }
        } else if (table == "diagnostics") {
            if (key == "enabled") {
                if (!ParseBool(value, out.diagnostics)) return fail("true or false");
                continue;
            }
        }
        error = "unknown key '" + std::string(key) + "' on line " + std::to_string(lineNumber);
        return false;
    }
    return true;
}

auto BuildTooltipText(const Configuration& config, BaseTier tier, UiLanguage language,
    char* output, std::size_t capacity) noexcept -> const char* {
    if (output == nullptr || capacity == 0) return nullptr;
    const bool visible = tier == BaseTier::Normal ? config.showNormal
        : tier == BaseTier::Exceptional ? config.showExceptional
        : tier == BaseTier::Elite ? config.showElite
        : false;
    const char* text = visible
        ? (config.style == Style::Short ? TierShortLabel(language, tier) : TierLabel(language, tier))
        : nullptr;
    if (text == nullptr) {
        output[0] = '\0';
        return nullptr;
    }
    const auto length = std::strlen(text);
    if (length >= capacity) {
        output[0] = '\0';
        return nullptr;
    }
    std::memcpy(output, text, length + 1);
    return output;
}

} // namespace RuffnecKk::BaseTierTooltip
