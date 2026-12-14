#!/usr/bin/env python3
"""从 D2R 的 weapons.txt / armor.txt 生成底材级别映射头文件。

数据来源是 D2RLoader 1.4.1 自身的表编译缓存：
    <game>\\d2rloader\\data\\compiler\\<gameVersion>\\data\\global\\excel\\{weapons,armor}.txt

规则：
    行自身 code、normcode  -> Normal
    ubercode               -> Exceptional
    ultracode              -> Elite

同一代码被映射到两个不同级别、或代码格式非法时，生成器报错退出且不写文件，
避免把错误标记静默带进插件。

用法：
    python tools/generate_base_tier_map.py
    python tools/generate_base_tier_map.py --compiler-root <dir> --output <file>
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import sys
from pathlib import Path

TIERS = {"normal": 1, "exceptional": 2, "elite": 3}
TIER_NAMES = {"normal": "Normal", "exceptional": "Exceptional", "elite": "Elite"}
CODE_COLUMNS = (("normcode", "normal"), ("ubercode", "exceptional"), ("ultracode", "elite"))
DEFAULT_COMPILER_ROOT = Path(
    r"E:\SteamLibrary\steamapps\common\Diablo II Resurrected\d2rloader\data\compiler"
)
HEADER_RELATIVE = Path("plugins") / "base-tier-tooltip" / "src" / "items" / "generated" / "base_tier_map.generated.hpp"
CODE_PATTERN = re.compile(r"^[a-z0-9]{1,4}$")


def repo_root() -> Path:
    return Path(__file__).resolve().parents[2]


def latest_compiler_dir(root: Path) -> Path:
    if not root.is_dir():
        raise SystemExit(f"compiler root not found: {root}")
    versions = [p for p in root.iterdir() if p.is_dir() and p.name[:1].isdigit()]
    if not versions:
        raise SystemExit(f"no game-version directory under {root}")

    def sort_key(path: Path) -> tuple:
        return tuple(int(part) for part in re.findall(r"\d+", path.name))

    return max(versions, key=sort_key)


def read_table(path: Path) -> tuple[list[str], list[list[str]]]:
    if not path.is_file():
        raise SystemExit(f"table not found: {path}")
    raw = path.read_bytes()
    text = raw.decode("utf-8")
    lines = text.splitlines()
    if not lines:
        raise SystemExit(f"table is empty: {path}")
    header = lines[0].split("\t")
    rows = [line.split("\t") for line in lines[1:] if line.strip()]
    return header, rows


def column_index(header: list[str], name: str, path: Path) -> int:
    try:
        return header.index(name)
    except ValueError:
        raise SystemExit(f"{path.name}: missing column '{name}'") from None


def cell(row: list[str], index: int) -> str:
    return row[index].strip().lower() if index < len(row) else ""


def collect(table_paths: list[Path]) -> tuple[dict[str, dict], list[str], dict[str, str]]:
    mapping: dict[str, dict] = {}
    warnings: list[str] = []
    digests: dict[str, str] = {}

    for path in table_paths:
        header, rows = read_table(path)
        digests[path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
        code_col = column_index(header, "code", path)
        name_col = column_index(header, "name", path)
        tier_cols = [(column_index(header, column, path), tier) for column, tier in CODE_COLUMNS]

        def note(code: str, tier: str, label: str) -> None:
            entry = mapping.setdefault(code, {"tiers": set(), "sources": []})
            entry["tiers"].add(tier)
            entry["sources"].append(f"{path.name}:{label}")

        for row in rows:
            label = row[name_col] if name_col < len(row) else "?"
            own = cell(row, code_col)
            if own:
                if not CODE_PATTERN.match(own):
                    raise SystemExit(f"{path.name}: invalid code '{own}' on row '{label}'")
                # 行自身的 code 与 normcode 同级：Orange/Axe 这类行自身的 code 就是普通级底材。
                note(own, "self", label)
            for index, tier in tier_cols:
                code = cell(row, index)
                if not code:
                    continue
                if not CODE_PATTERN.match(code):
                    raise SystemExit(f"{path.name}: invalid code '{code}' on row '{label}'")
                note(code, tier, label)

    return mapping, warnings, digests


# 行自身 code 只在该代码没有被 normcode/ubercode/ultracode 引用时生效；
# 否则它属于升级链中间行（如 6bs 同时是 9bs 的 ultracode），以引用列为准。
REFERENCE_TIERS = {"normal", "exceptional", "elite"}


REFERENCE_TIERS = ("normal", "exceptional", "elite")


def sort_key(item: tuple[str, str]) -> bytes:
    """与 C++ 端 strcmp 等价的小端字节序：低位字节优先。"""
    return bytes((ord(char) for char in item[0]))


def build(mapping: dict[str, dict]) -> list[tuple[str, str]]:
    """按引用列解析级别；行自身 code 未被引用时视为普通级。"""
    resolved: list[tuple[str, str]] = []
    conflicts: list[tuple[str, list[str]]] = []
    for code, entry in sorted(mapping.items()):
        tiers = sorted(entry["tiers"] & set(REFERENCE_TIERS))
        if len(tiers) > 1:
            conflicts.append((code, tiers))
            continue
        resolved.append((code, tiers[0] if tiers else "normal"))
    if conflicts:
        detail = "; ".join(f"{code} -> {tiers}" for code, tiers in conflicts)
        raise SystemExit(f"conflicting base tiers for the same code: {detail}")
    return sorted(resolved, key=sort_key)


def pack(code: str) -> int:
    packed = 0x20202020
    for index, char in enumerate(code[:4]):
        packed = (packed & ~(0xFF << (index * 8))) | (ord(char) << (index * 8))
    return packed


def render(
    entries: list[tuple[str, str]], game_version: str, digests: dict[str, str], warnings: list[str]
) -> str:
    lines = [
        "#pragma once",
        "",
        "// 由 tools/generate_base_tier_map.py 生成，请勿手改。",
        "// 数据来源：D2RLoader 表编译缓存（只读）。",
        f"// gameVersion: {game_version}",
    ]
    for name in sorted(digests):
        lines.append(f"// {name} sha256: {digests[name]}")
    if warnings:
        lines.append(f"// warnings: {len(warnings)}")
        for warning in warnings:
            lines.append(f"//   {warning}")
    lines += [
        "",
        "#include \"../base_tier.hpp\"",
        "",
        "#include <cstdint>",
        "",
        "namespace RuffnecKk::BaseTierTooltip::Generated {",
        "",
        "struct BaseTierEntry {",
        "    std::uint32_t packedCode;",
        "    BaseTier tier;",
        "};",
        "",
        f"// {len(entries)} 条，按 packedCode 升序。",
        "inline constexpr BaseTierEntry BaseTierMap[] = {",
    ]
    for code, tier in entries:
        packed = pack(code)
        literal = "".join(
            chr((packed >> (8 * i)) & 0xFF) if (packed >> (8 * i)) & 0xFF != 0x20 else " "
            for i in range(4)
        )
        lines.append(
            f'    {{0x{packed:08X}U, BaseTier::{TIER_NAMES[tier]}}}, // {code:<4}{" " if literal.strip() == code else ""}'
        )
    lines += ["};", "", "} // namespace RuffnecKk::BaseTierTooltip::Generated", ""]
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler-root", type=Path, default=DEFAULT_COMPILER_ROOT)
    parser.add_argument("--version", default=None, help="game-version directory name, e.g. 3.4.95041")
    parser.add_argument("--output", type=Path, default=None)
    parser.add_argument("--check", action="store_true", help="fail if the existing header is stale")
    args = parser.parse_args(argv)

    root = args.compiler_root
    version_dir = (root / args.version) if args.version else latest_compiler_dir(root)
    excel = version_dir / "data" / "global" / "excel"
    tables = [excel / "weapons.txt", excel / "armor.txt"]

    mapping, warnings, digests = collect(tables)
    entries = build(mapping)
    header = render(entries, version_dir.name, digests, warnings)

    output = args.output or (repo_root() / HEADER_RELATIVE)
    if args.check:
        existing = output.read_text(encoding="utf-8") if output.is_file() else ""
        if existing.replace("\r\n", "\n") != header:
            print(f"generated header is stale: {output}", file=sys.stderr)
            return 1
        print(f"header is current: {output}")
        return 0

    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header, encoding="utf-8", newline="\n")
    for warning in warnings:
        print(f"warning: {warning}", file=sys.stderr)
    print(f"wrote {len(entries)} entries from {version_dir.name} to {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
