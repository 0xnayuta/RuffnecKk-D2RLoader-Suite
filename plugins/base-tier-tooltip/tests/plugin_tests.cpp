// P0 冒烟测试：验证 DLL 导出、清单资源、配置资源与默认配置内容。
// 正式加载 DLL 只执行 DllMain；D2RLoader 入口只在 D2RLoader 主动调用时运行。
// 本测试不调用任何游戏函数，也不注册任何监听器。

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

auto Fail(const std::string& message) -> int {
    std::cerr << "base-tier-tooltip smoke: " << message << '\n';
    return 1;
}

auto ReadRcData(HMODULE module, WORD id) -> std::vector<unsigned char> {
    const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (resource == nullptr) return {};
    HGLOBAL handle = LoadResource(module, resource);
    if (handle == nullptr) return {};
    const DWORD size = SizeofResource(module, resource);
    const auto* data = static_cast<const unsigned char*>(LockResource(handle));
    if (data == nullptr) return {};
    return {data, data + size};
}

auto ReadFileBytes(const wchar_t* path) -> std::string {
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"rb") != 0 || file == nullptr) return {};
    std::string contents;
    char buffer[4096];
    size_t read{};
    while ((read = fread(buffer, 1, sizeof(buffer), file)) != 0) contents.append(buffer, read);
    fclose(file);
    return contents;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return Fail("usage: <dll> <default-config.toml>");

    // LOAD_LIBRARY_AS_DATAFILE does not populate the export table, so the DLL is
    // loaded normally. Its only dependencies are the CRT and KERNEL32.
    HMODULE module = LoadLibraryExW(argv[1], nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (module == nullptr) return Fail("DLL could not be loaded: " + std::to_string(GetLastError()));

    for (const char* exportName : {"D2RLoaderGetPluginInfo", "D2RLoaderLoadPlugin", "D2RLoaderUnloadPlugin"}) {
        if (GetProcAddress(module, exportName) == nullptr) return Fail(std::string("missing ") + exportName);
    }

    const auto manifest = ReadRcData(module, 0x03E9);
    // ABI 5 的清单资源是单个 DWORD。
    if (manifest.size() != sizeof(std::uint32_t)) return Fail("plugin manifest resource is not one DWORD");
    std::uint32_t abi{};
    std::memcpy(&abi, manifest.data(), sizeof(abi));
    if (abi != 5) return Fail("plugin manifest ABI is " + std::to_string(abi) + ", expected 5");

    const auto config = ReadRcData(module, 0x03EA);
    if (config.empty()) return Fail("embedded default config is missing");
    const std::string embedded(config.begin(), config.end());

    // 嵌入式配置必须与源文件逐字节一致。
    const std::string source = ReadFileBytes(argv[2]);
    if (source.empty()) return Fail("default config could not be opened");
    if (embedded != source) return Fail("embedded config differs from config/ruffneckk-base-tier-tooltip.toml");

    for (const char* key : {"display_mode = \"separate_line\"", "style = \"full\"", "[base_tier_tooltip]", "enabled = true"}) {
        if (source.find(key) == std::string::npos) return Fail(std::string("default config lacks ") + key);
    }

    FreeLibrary(module);
    std::cout << "base-tier-tooltip smoke: ok\n";
    return 0;
}
