#include "suffix.hpp"

namespace RuffnecKk::BaseTierTooltip {
namespace {

// D2 的颜色标记是 0xFF 后跟一个色号字符（如 0xFF 'c' 0x30）。游戏文本以 UTF-8 传出，
// 因此 0xFF 会表现为 "ÿ"（C3 BF），部分 mod 则输出 U+FFFD。
constexpr std::string_view LatinSmallYWithDiaeresis = "\xc3\xbf";
constexpr std::string_view ReplacementCharacter = "\xef\xbf\xbd";

auto MarkerLengthAt(std::string_view text, std::size_t index) noexcept -> std::size_t {
    if (text.substr(index, LatinSmallYWithDiaeresis.size()) == LatinSmallYWithDiaeresis) return 2;
    if (text.substr(index, ReplacementCharacter.size()) == ReplacementCharacter) return 3;
    return 0;
}

// 属性行形如 "键：值"，键与值之间是 ASCII 冒号或全角冒号（U+FF1A，UTF-8 EF BC 9A）。
constexpr std::string_view FullWidthColon = "\xef\xbc\x9a";

auto IsStatLine(std::string_view line) noexcept -> bool {
    for (std::size_t index = 0; index < line.size(); ++index) {
        if (line[index] == ':') return true;
        if (line.substr(index, FullWidthColon.size()) == FullWidthColon) return true;
    }
    return false;
}

// 正文中是否已有完全相同的整行；用于避免重复插入。
auto HasExactLine(std::string_view body, std::string_view line) noexcept -> bool {
    std::size_t begin{};
    while (begin <= body.size()) {
        const auto end = body.find('\n', begin);
        const auto segment = body.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin);
        if (segment == line) return true;
        if (end == std::string_view::npos) return false;
        begin = end + 1;
    }
    return false;
}

// 正文末行（即视觉上的名称行）的起止位置。
struct LastLine {
    std::size_t start;
    std::string_view text;
};

auto FindLastLine(std::string_view body) noexcept -> LastLine {
    const auto previousBreak = body.rfind('\n');
    const auto start = previousBreak == std::string_view::npos ? 0 : previousBreak + 1;
    return {start, body.substr(start)};
}

auto TrimRightAscii(std::string_view line) noexcept -> std::string_view {
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) {
        line.remove_suffix(1);
    }
    return line;
}

// 一行全是颜色标记加控制字符（例如只有换行）时视为空行。
auto IsBlankLine(std::string_view line) noexcept -> bool {
    for (std::size_t index = 0; index < line.size();) {
        const auto marker = MarkerLengthAt(line, index);
        if (marker != 0) {
            index += marker + 2;
            continue;
        }
        const auto c = static_cast<unsigned char>(line[index]);
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return false;
        ++index;
    }
    return true;
}

} // namespace

auto AppendNameSuffix(std::string_view body, std::string_view suffix,
    std::string& output) -> bool {
    if (suffix.empty() || body.empty()) return false;

    // Body 使用原生存储顺序：首行是视觉上的最底行，名称行在末尾（shared_events.h:344）。
    // 取存储顺序的最后一行，再用"不是属性行"确认它是名称。
    const auto [lineStart, line] = FindLastLine(body);

    if (IsBlankLine(line) || IsStatLine(line)) return false;

    // 名称行可能带颜色标记前缀（如"超强"是白字），后缀必须落在可见文字之后。
    const auto trimmed = TrimRightAscii(line);
    if (trimmed.empty()) return false;

    output.clear();
    output.reserve(body.size() + suffix.size());
    output.append(body.substr(0, lineStart));
    output.append(trimmed);
    output.append(suffix);
    return true;
}

auto InsertLineBeforeName(std::string_view body, std::string_view line,
    std::string& output) -> bool {
    if (line.empty() || body.empty()) return false;
    if (HasExactLine(body, line)) return false; // 幂等：已有同一行则不动。

    const auto [lineStart, nameLine] = FindLastLine(body);
    if (IsBlankLine(nameLine) || IsStatLine(nameLine)) return false;

    output.clear();
    output.reserve(body.size() + line.size() + 1);
    output.append(body.substr(0, lineStart));
    output.append(line);
    output.push_back('\n');
    output.append(nameLine);
    return true;
}

} // namespace RuffnecKk::BaseTierTooltip
