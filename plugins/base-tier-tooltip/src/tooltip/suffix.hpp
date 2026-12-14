#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace RuffnecKk::BaseTierTooltip {

// 把后缀追加到物品名称之后。
//
// Body 按原生存储顺序传递，而游戏自下而上渲染，所以正文的**最后一行**才是
// 视觉上的名称行（shared_events.h:344）：
//   单手伤害：8 - 22
//   需要等级：18
//   角斗短剑 (36)          <- 存储顺序的最后一行
// 用行内容双重确认：最后一行既不是空白行，也不是 "键：值" 属性行。
//
// 追加位置取该行末尾（跳过行尾 ASCII 空白），保留行内已有的颜色标记。
// 找到名称行返回 true 并写 output；否则返回 false，调用方不得改写正文。
[[nodiscard]] auto AppendNameSuffix(std::string_view body, std::string_view suffix,
    std::string& output) -> bool;

// 在名称行**之上**插入一行（视觉上紧贴名称下方）。
//
// 存储顺序自下而上，因此"视觉上位于名称下方"= 存储顺序中排在名称行之前：
//   [手甲, 需要等级, 角斗短剑]  →  [手甲, 需要等级, 底材级别：扩展级, 角斗短剑]
// 渲染后即为：
//   角斗短剑
//   底材级别：扩展级
//   需要等级
// 同样用末行内容确认为名称行；正文若已含该行则返回 false（幂等）。
[[nodiscard]] auto InsertLineBeforeName(std::string_view body, std::string_view line,
    std::string& output) -> bool;

} // namespace RuffnecKk::BaseTierTooltip
