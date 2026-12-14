#include <D2RLPlugin/api.h>
#include <D2RLPlugin/item.h>
#include <D2RLPlugin/shared_events.h>

#include "config.hpp"
#include "items/base_tier.hpp"
#include "localization.hpp"
#include "plugin_info.hpp"
#include "tooltip/ground_label.hpp"
#include "tooltip/suffix.hpp"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace RuffnecKk::BaseTierTooltip {
namespace {

constexpr D2RL::PluginInfo Info{
    .infoSize = D2RL::PluginInfoSize,
    .abiVersion = D2RL_PLUGIN_ABI_VERSION,
    .id = "ruffneckk-base-tier-tooltip",
    .name = "Base Tier Tooltip",
    .version = PluginVersion,
    .author = "RuffnecKk",
    .description =
        "Shows whether a weapon or armor base item is Normal, Exceptional, or Elite.",
    .flags = D2RL::PluginFlags::Client,
};

constexpr std::size_t MaximumConfigBytes = 65'536;
constexpr char ErrorPrefix[] = "BaseTierTooltip: ";

const D2RL::PluginContext* Context{};
const D2RL::SharedEventService* SharedEvents{};
const D2RL::ItemService* Items{};
D2RL::SharedEvents::ListenerHandle TooltipHandle = D2RL::SharedEvents::InvalidHandle;
D2RL::SharedEvents::ListenerHandle DefenseHandle = D2RL::SharedEvents::InvalidHandle;
D2RL::SharedEvents::ListenerHandle EditHandle = D2RL::SharedEvents::InvalidHandle;
D2RL::SharedEvents::ListenerHandle GroundHandle = D2RL::SharedEvents::InvalidHandle;
Configuration Settings{};
std::array<char, MaximumConfigBytes> ConfigBuffer{};

// 语言由 LocalizationService 提供；加载时表往往尚未就绪，因此在 Tooltip 回调中
// 首次成功识别后就固定，之后不再重复查询。
std::atomic<bool> LanguageResolved{false};
std::atomic<UiLanguage> DetectedLanguage{UiLanguage::English};
std::atomic<bool> LanguagePendingLogged{false};
std::atomic<std::uint32_t> DiagnosticsSeen{0};

void LogError(const char* detail) noexcept {
    if (Context == nullptr) return;
    char message[512]{};
    std::snprintf(message, sizeof(message), "%s%s", ErrorPrefix, detail);
    Context->LogError(message);
}

void LogWarn(const char* detail) noexcept {
    if (Context == nullptr) return;
    char message[512]{};
    std::snprintf(message, sizeof(message), "%s%s", ErrorPrefix, detail);
    Context->LogWarn(message);
}

void LogInfo(const char* detail) noexcept {
    if (Context == nullptr) return;
    char message[512]{};
    std::snprintf(message, sizeof(message), "%s%s", ErrorPrefix, detail);
    Context->LogInfo(message);
}

// 配置为 auto 时跟随客户端语言；显式指定时忽略检测结果。
auto AutoLanguage() noexcept -> bool {
    return !Settings.language.has_value();
}

auto ActiveLanguage() noexcept -> UiLanguage {
    return Settings.language.value_or(DetectedLanguage.load(std::memory_order_acquire));
}

// 尝试识别一次；失败时保持上一次的值并只记录一次日志。
void EnsureLanguage(const D2RL::PluginContext* context) noexcept {
    if (!AutoLanguage()) return;
    if (LanguageResolved.load(std::memory_order_acquire)) return;

    const D2RL::LocalizationService* localization{};
    if (D2RL::QueryService(context, D2RL::ServiceId::Localization,
            D2RL::LocalizationService::AbiVersion,
            reinterpret_cast<const void**>(&localization))
            != D2RL::ServiceQueryResult::Success
        || !D2RL::HasLocalizationServiceField(localization, D2RL::LocalizationServiceRequiredSize)
        || localization->getStringByKey == nullptr) {
        if (!LanguagePendingLogged.exchange(true, std::memory_order_acq_rel)) {
            LogWarn("localization service is unavailable; the detected UI language stays English.");
        }
        return;
    }

    std::array<char, 128> buffer{};
    std::uint32_t required{};
    if (localization->getStringByKey(context, "d2r:ItemStats1h", buffer.data(),
            static_cast<std::uint32_t>(buffer.size()), &required)
            != D2RL::Localization::Result::Success
        || required == 0U || required > buffer.size()
        || buffer[required - 1U] != '\0') {
        return;
    }

    const auto language = DetectLanguage(std::string_view(buffer.data(), required - 1U));
    // D2RLoader 的语言表在早期可能回显键名；只有精确匹配一种译文才接受。
    if (!language) return;

    DetectedLanguage.store(*language, std::memory_order_release);
    LanguageResolved.store(true, std::memory_order_release);

    char message[160]{};
    std::snprintf(message, sizeof(message), "UI language detected: %.*s.",
        static_cast<int>(LanguageCode(*language).size()), LanguageCode(*language).data());
    LogInfo(message);
}

void LoadConfiguration() noexcept {
    std::uint32_t requiredSize{};
    if (!D2RL::ReadConfig(Context, ConfigBuffer.data(),
            static_cast<std::uint32_t>(ConfigBuffer.size()), &requiredSize)) {
        char detail[192]{};
        std::snprintf(detail, sizeof(detail),
            "configuration could not be read (%u bytes required); defaults in use.",
            requiredSize);
        LogWarn(detail);
        return;
    }

    Configuration parsed{};
    std::string error;
    if (!ParseConfiguration(std::string_view(ConfigBuffer.data()), parsed, error)) {
        char detail[512]{};
        std::snprintf(detail, sizeof(detail),
            "invalid configuration (%s); defaults in use.", error.c_str());
        LogWarn(detail);
        return;
    }
    Settings = parsed;
}

auto ReadItemInfo(D2RL::ItemHandle item, D2RL::Items::ItemInfo& info) noexcept -> bool {
    if (Items == nullptr || Items->getItemInfo == nullptr
        || item == D2RL::InvalidItemHandle) {
        return false;
    }
    info = {.structSize = D2RL::Items::ItemInfoSize};
    return Items->getItemInfo(Context, item, &info) == D2RL::Items::Result::Success;
}

// Body 编辑：只在 name_suffix 模式下工作，把级别追加到名称行末尾。
auto TierVisible(BaseTier tier) noexcept -> bool {
    switch (tier) {
    case BaseTier::Normal: return Settings.showNormal;
    case BaseTier::Exceptional: return Settings.showExceptional;
    case BaseTier::Elite: return Settings.showElite;
    default: return false;
    }
}

// 诊断上限：只输出前若干件，避免长时间游戏后刷爆日志。
constexpr std::uint32_t DiagnosticsLimit = 12;

constexpr auto TierName(BaseTier tier) noexcept -> const char* {
    switch (tier) {
    case BaseTier::Normal: return "Normal";
    case BaseTier::Exceptional: return "Exceptional";
    case BaseTier::Elite: return "Elite";
    default: return "Unknown";
    }
}

constexpr auto ContainerName(D2RL::Items::ItemContainer container) noexcept -> const char* {
    switch (container) {
    case D2RL::Items::ItemContainer::Equipment: return "equipment";
    case D2RL::Items::ItemContainer::Cursor: return "cursor";
    case D2RL::Items::ItemContainer::Belt: return "belt";
    case D2RL::Items::ItemContainer::Inventory: return "inventory";
    case D2RL::Items::ItemContainer::Cube: return "cube";
    case D2RL::Items::ItemContainer::Trade: return "trade";
    case D2RL::Items::ItemContainer::PersonalStash: return "personal_stash";
    case D2RL::Items::ItemContainer::SharedStash: return "shared_stash";
    case D2RL::Items::ItemContainer::CustomPage: return "custom_page";
    case D2RL::Items::ItemContainer::Ground: return "ground";
    default: return "unknown";
    }
}

constexpr auto QualityName(D2RL::Items::Quality quality) noexcept -> const char* {
    switch (quality) {
    case D2RL::Items::Quality::Inferior: return "inferior";
    case D2RL::Items::Quality::Normal: return "normal";
    case D2RL::Items::Quality::Superior: return "superior";
    case D2RL::Items::Quality::Magic: return "magic";
    case D2RL::Items::Quality::Set: return "set";
    case D2RL::Items::Quality::Rare: return "rare";
    case D2RL::Items::Quality::Unique: return "unique";
    default: return "other";
    }
}

void LogItemDiagnostics(const D2RL::Items::ItemInfo& info, std::optional<BaseTier> tier) noexcept {
    if (!Settings.diagnostics) return;
    if (DiagnosticsSeen.fetch_add(1, std::memory_order_relaxed) >= DiagnosticsLimit) return;

    char code[5]{};
    for (std::size_t index = 0; index < 4; ++index) {
        const auto byte = static_cast<unsigned char>((info.code >> (8 * index)) & 0xFFU);
        code[index] = byte == 0x20 || byte == 0 ? '\0' : static_cast<char>(byte);
    }
    char message[256]{};
    std::snprintf(message, sizeof(message),
        "diagnostics: code=%s tier=%s quality=%s container=%s ilvl=%u classId=%u",
        code[0] != '\0' ? code : "none", TierName(tier.value_or(BaseTier::Unknown)),
        QualityName(info.quality), ContainerName(info.container), info.itemLevel, info.classId);
    LogInfo(message);
}

// Body 编辑是唯一同时覆盖"显示物品"与"对比物品"的通道（shared_events.h:385）。
// 附加文本监听器只对显示物品触发，因此独立行也走这里。
void __cdecl OnTooltipBodyEdit(
    const D2RL::PluginContext* context,
    D2RL::SharedEvents::ItemTooltipEditEvent* event,
    void*
) noexcept {
    if (event == nullptr
        || event->structSize < D2RL::SharedEvents::ItemTooltipEditEventSize
        || event->part != D2RL::SharedEvents::ItemTooltipEditPart::Body
        || event->text == nullptr
        || event->replacement == nullptr) {
        return;
    }

    EnsureLanguage(context);

    D2RL::Items::ItemInfo info{};
    if (!ReadItemInfo(event->item, info) || info.code == 0) return;
    const auto tier = LookupTier(info.code);
    LogItemDiagnostics(info, tier);
    if (!tier) return;

    std::string replaced;
    if (Settings.mode == DisplayMode::NameSuffix) {
        const auto* const label = TierShortLabel(ActiveLanguage(), *tier);
        if (label == nullptr) return;
        if (!TierVisible(*tier)) return;
        // 名称后缀用短格式并加方括号，避免与名称自带的 "(36)" 混淆。
        char suffix[96]{};
        const auto written = std::snprintf(suffix, sizeof(suffix), " [%s]", label);
        if (written <= 0 || static_cast<std::size_t>(written) >= sizeof(suffix)) return;
        if (!AppendNameSuffix(std::string_view(event->text, event->length), suffix, replaced)) return;
    } else {
        std::array<char, 128> line{};
        if (BuildTooltipText(Settings, *tier, ActiveLanguage(), line.data(), line.size()) == nullptr) return;
        if (!InsertLineBeforeName(std::string_view(event->text, event->length), line.data(), replaced)) return;
    }

    if (replaced.size() + 1 > event->replacementCapacity) return;
    std::memcpy(event->replacement, replaced.data(), replaced.size() + 1);
    event->replacementLength = static_cast<std::uint32_t>(replaced.size());
}

void __cdecl OnItemTooltip(
    const D2RL::PluginContext* context,
    D2RL::SharedEvents::ItemTooltipEvent* event,
    void*
) noexcept {
    if (event == nullptr
        || event->structSize < D2RL::SharedEvents::ItemTooltipEventRequiredSize
        || event->text == nullptr
        || event->capacity == 0) {
        return;
    }

    EnsureLanguage(context);
    D2RL::Items::ItemInfo info{};
    if (!ReadItemInfo(event->item, info) || info.code == 0) return;

    // name_suffix 模式下由 Body 编辑负责，这里不再追加独立行，避免重复。
    if (Settings.mode == DisplayMode::NameSuffix) return;

    const auto tier = LookupTier(info.code);
    LogItemDiagnostics(info, tier);
    if (!tier) return;
    if (!TierVisible(*tier)) return;

    std::array<char, 128> text{};
    if (BuildTooltipText(Settings, *tier, ActiveLanguage(), text.data(), text.size()) == nullptr) return;

    // 缓冲区属于本监听器且由 D2RLoader 授予容量；只写入其上限之内的内容。
    const auto length = static_cast<std::uint32_t>(std::strlen(text.data()));
    if (length >= event->capacity) return;
    std::memcpy(event->text, text.data(), length + 1);
    event->length = length;
}

auto QueryServices() noexcept -> bool {
    if (D2RL::QueryService(Context, D2RL::ServiceId::SharedEvent,
            D2RL::SharedEventService::AbiVersion,
            reinterpret_cast<const void**>(&SharedEvents))
            != D2RL::ServiceQueryResult::Success
        || !D2RL::HasSharedEventServiceField(
            SharedEvents, D2RL::SharedEventServiceRequiredSize)
        || SharedEvents->registerItemTooltipListener == nullptr) {
        LogError("SharedEventService item-tooltip registration is unavailable.");
        return false;
    }
    if (D2RL::QueryService(Context, D2RL::ServiceId::Item,
            D2RL::ItemService::AbiVersion,
            reinterpret_cast<const void**>(&Items))
            != D2RL::ServiceQueryResult::Success
        || !D2RL::HasItemServiceField(Items, D2RL::ItemServiceRequiredSize)
        || Items->getItemInfo == nullptr) {
        LogError("ItemService item inspection is unavailable.");
        return false;
    }
    return true;
}

// 区域边缘（Top/Bottom）不可靠：D2R 的 tooltip 分槽拼装，属性区顶端实测落在
// "剑类 - 攻击速度" 与 "镶孔" 之间，而不是名称之下。因此锚定原生具名行。
//
// 武器没有 Defense 行、盾牌没有 Damage 行，两个监听器各锚一行的 "紧邻上方"：
// 命中者就是属性区的第一行，未命中者按 fallback=Omit 不出现。
struct AnchorTarget {
    D2RL::SharedEvents::ItemTooltipAnchor anchor;
    D2RL::SharedEvents::ListenerHandle* handle;
};

auto RegisterAnchored(const AnchorTarget& target) noexcept -> bool {
    const D2RL::SharedEvents::ItemTooltipListener listener{
        .structSize = D2RL::SharedEvents::ItemTooltipListenerSize,
        .priority = 0,
        .slot = 0,
        .region = D2RL::SharedEvents::ItemTooltipRegion::Attributes,
        .position = D2RL::SharedEvents::ItemTooltipPosition::AboveAnchor,
        .anchor = target.anchor,
        .fallback = D2RL::SharedEvents::ItemTooltipFallback::Omit,
        .callback = OnItemTooltip,
    };
    *target.handle = D2RL::SharedEvents::InvalidHandle;
    if (SharedEvents->registerItemTooltipListener(Context, &listener, target.handle)
            != D2RL::SharedEvents::Result::Success
        || *target.handle == D2RL::SharedEvents::InvalidHandle) {
        *target.handle = D2RL::SharedEvents::InvalidHandle;
        return false;
    }
    return true;
}

auto RegisterTooltip() noexcept -> bool {
    using Anchor = D2RL::SharedEvents::ItemTooltipAnchor;
    const bool damageOk = RegisterAnchored({Anchor::Damage, &TooltipHandle});
    const bool defenseOk = RegisterAnchored({Anchor::Defense, &DefenseHandle});
    if (!damageOk && !defenseOk) {
        LogError("item-tooltip listener registration failed.");
        return false;
    }
    return true;
}

// 地面标签只改文本，不动 palette，保留游戏原本的品质配色。
void __cdecl OnGroundLabel(
    const D2RL::PluginContext*,
    D2RL::SharedEvents::GroundItemLabelEvent* event,
    void*
) noexcept {
    if (event == nullptr || event->text == nullptr || event->replacement == nullptr) return;
    if (event->replacementLength != 0) return; // 已有插件改写过，避免叠加。
    if (event->length == 0) return;

    D2RL::Items::ItemInfo info{.structSize = D2RL::Items::ItemInfoSize};
    if (!ReadItemInfo(event->item, info) || info.code == 0) return;

    const auto tier = LookupTier(info.code);
    LogItemDiagnostics(info, tier);
    if (!tier) return;

    const auto written = BuildGroundLabel(Settings, *tier, ActiveLanguage(),
        std::string_view(event->text, event->length), event->replacement, event->replacementCapacity);
    if (written == 0) return;
    event->replacementLength = static_cast<std::uint32_t>(written);
}

auto RegisterGroundLabels() noexcept -> bool {
    if (!D2RL::HasSharedEventServiceField(SharedEvents, D2RL::SharedEventServiceGroundItemLabelFieldEnd)
        || SharedEvents->registerGroundItemLabelListener == nullptr
        || SharedEvents->unregisterGroundItemLabelListener == nullptr) {
        LogWarn("ground item label listener is unavailable on this loader.");
        return false;
    }
    const D2RL::SharedEvents::GroundItemLabelListener listener{
        .structSize = D2RL::SharedEvents::GroundItemLabelListenerSize,
        .priority = 0,
        .callback = OnGroundLabel,
    };
    GroundHandle = D2RL::SharedEvents::InvalidHandle;
    if (SharedEvents->registerGroundItemLabelListener(Context, &listener, &GroundHandle)
            != D2RL::SharedEvents::Result::Success
        || GroundHandle == D2RL::SharedEvents::InvalidHandle) {
        GroundHandle = D2RL::SharedEvents::InvalidHandle;
        LogWarn("ground item label listener registration failed.");
        return false;
    }
    return true;
}

// 首选通道：Body 编辑同时覆盖显示物品与对比物品。
auto RegisterBodyEdit() noexcept -> bool {
    if (!D2RL::HasSharedEventServiceField(
            SharedEvents, D2RL::SharedEventServiceItemTooltipEditFieldEnd)
        || SharedEvents->registerItemTooltipEditListener == nullptr) {
        LogWarn("item-tooltip body edit is unavailable on this loader.");
        return false;
    }
    const D2RL::SharedEvents::ItemTooltipEditListener listener{
        .structSize = D2RL::SharedEvents::ItemTooltipEditListenerSize,
        .priority = 0,
        .callback = OnTooltipBodyEdit,
    };
    EditHandle = D2RL::SharedEvents::InvalidHandle;
    if (SharedEvents->registerItemTooltipEditListener(Context, &listener, &EditHandle)
            != D2RL::SharedEvents::Result::Success
        || EditHandle == D2RL::SharedEvents::InvalidHandle) {
        LogWarn("item-tooltip body edit registration failed; keeping the separate line.");
        EditHandle = D2RL::SharedEvents::InvalidHandle;
        return false;
    }
    return true;
}

void UnregisterTooltip() noexcept {
    for (auto* handle : {&TooltipHandle, &DefenseHandle}) {
        if (SharedEvents != nullptr
            && SharedEvents->unregisterItemTooltipListener != nullptr
            && *handle != D2RL::SharedEvents::InvalidHandle) {
            SharedEvents->unregisterItemTooltipListener(Context, *handle);
        }
        *handle = D2RL::SharedEvents::InvalidHandle;
    }
    if (SharedEvents != nullptr
        && SharedEvents->unregisterItemTooltipEditListener != nullptr
        && EditHandle != D2RL::SharedEvents::InvalidHandle) {
        SharedEvents->unregisterItemTooltipEditListener(Context, EditHandle);
    }
    EditHandle = D2RL::SharedEvents::InvalidHandle;
    if (SharedEvents != nullptr
        && SharedEvents->unregisterGroundItemLabelListener != nullptr
        && GroundHandle != D2RL::SharedEvents::InvalidHandle) {
        SharedEvents->unregisterGroundItemLabelListener(Context, GroundHandle);
    }
    GroundHandle = D2RL::SharedEvents::InvalidHandle;
}

} // namespace

D2RL_PLUGIN_EXPORT auto D2RLoaderGetPluginInfo() noexcept
    -> const D2RL::PluginInfo* {
    return &Info;
}

D2RL_PLUGIN_EXPORT auto D2RLoaderLoadPlugin(
    const D2RL::PluginContext* context
) noexcept -> bool {
    if (!D2RL::HasContext(context) || context->abiVersion != D2RL_PLUGIN_ABI_VERSION) {
        return false;
    }

    Context = context;
    SharedEvents = nullptr;
    Items = nullptr;
    TooltipHandle = D2RL::SharedEvents::InvalidHandle;
    DefenseHandle = D2RL::SharedEvents::InvalidHandle;
    EditHandle = D2RL::SharedEvents::InvalidHandle;
    GroundHandle = D2RL::SharedEvents::InvalidHandle;
    Settings = {};

    const auto* runtimeBuild = D2RL::GetBuildName(context);
    char buildMessage[256]{};
    std::snprintf(buildMessage, sizeof(buildMessage),
        "SDK-only plugin, no native fingerprint is installed or required; observed D2R build-name=%s.",
        runtimeBuild && runtimeBuild[0] != '\0' ? runtimeBuild : "unknown");
    LogInfo(buildMessage);

    LoadConfiguration();
    if (!Settings.enabled) {
        LogInfo("disabled in configuration; no listener registered.");
        return true;
    }

    if (!QueryServices()) return false;
    LanguageResolved.store(false, std::memory_order_release);
    DetectedLanguage.store(UiLanguage::English, std::memory_order_release);
    LanguagePendingLogged.store(false, std::memory_order_release);
    DiagnosticsSeen.store(0, std::memory_order_relaxed);
    if (AutoLanguage()) {
        EnsureLanguage(context);
        if (!LanguageResolved.load(std::memory_order_acquire)) {
            LogInfo("UI language is not ready yet; detection retries on the first item tooltip.");
        }
    }
    // Body 编辑覆盖显示物品与对比物品，因此优先使用；失败时才退回附加文本，
    // 后者只对显示物品生效，对比窗口不会有底材行。
    const bool bodyEditActive = RegisterBodyEdit();
    if (!bodyEditActive) {
        LogWarn("falling back to an anchored addition; comparison tooltips will not show the tier.");
        Settings.mode = DisplayMode::SeparateLine;
        if (!RegisterTooltip()) return false;
    }

    const bool groundActive = Settings.showOnGround && RegisterGroundLabels();

    char loaded[512]{};
    std::snprintf(loaded, sizeof(loaded),
        "%s%s by RuffnecKk loaded: ABI 5; mode=%s; source=%s; style=%s; language=%s; show=%s%s%s; ground=%s; diagnostics=%s; base item codes=%zu.",
        ErrorPrefix, "0.1.0",
        Settings.mode == DisplayMode::NameSuffix ? "name_suffix" : "separate_line",
        bodyEditActive ? "body_edit" : "addition",
        Settings.style == Style::Short ? "short" : "full",
        AutoLanguage() ? "auto" : LanguageCode(*Settings.language).data(),
        Settings.showNormal ? "normal " : "",
        Settings.showExceptional ? "exceptional " : "",
        Settings.showElite ? "elite" : "",
        groundActive ? "on" : "off",
        Settings.diagnostics ? "on" : "off",
        BaseTierEntryCount());
    LogInfo(loaded);
    return true;
}

D2RL_PLUGIN_EXPORT void D2RLoaderUnloadPlugin() noexcept {
    UnregisterTooltip();
    LanguageResolved.store(false, std::memory_order_release);
    DetectedLanguage.store(UiLanguage::English, std::memory_order_release);
    LanguagePendingLogged.store(false, std::memory_order_release);
    DiagnosticsSeen.store(0, std::memory_order_relaxed);
    Items = nullptr;
    SharedEvents = nullptr;
    Settings = {};
    Context = nullptr;
}

} // namespace RuffnecKk::BaseTierTooltip
