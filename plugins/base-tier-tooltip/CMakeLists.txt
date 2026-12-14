if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.28)
    project(RuffnecKkBaseTierTooltip LANGUAGES CXX RC)
    include(CTest)
    add_subdirectory(../../third_party/PluginSDK-v5 "${CMAKE_BINARY_DIR}/_deps/PluginSDK-v5")
    add_subdirectory(../../common "${CMAKE_BINARY_DIR}/_deps/common")
endif()

add_library(ruffneckk_base_tier_tooltip SHARED
    src/plugin.cpp
    src/config.cpp
    src/items/base_tier.cpp
    src/localization.cpp
    src/tooltip/suffix.cpp
    src/tooltip/ground_label.cpp
    src/plugin.rc
)

target_link_libraries(ruffneckk_base_tier_tooltip PRIVATE
    RuffnecKk::CommonV5
)
target_compile_features(ruffneckk_base_tier_tooltip PRIVATE cxx_std_20)
# 源码含中文字面量；不指定 /utf-8 时 MSVC 按系统代码页（此处 936）解析并报 C4819。
target_compile_options(ruffneckk_base_tier_tooltip PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
)
set_target_properties(ruffneckk_base_tier_tooltip PROPERTIES
    OUTPUT_NAME "d2rl-ruffneckk-base-tier-tooltip"
    PREFIX ""
)

d2rlplugin_embed_config(
    TARGET ruffneckk_base_tier_tooltip
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/config/ruffneckk-base-tier-tooltip.toml"
)

if(BUILD_TESTING)
    add_executable(ruffneckk_base_tier_tooltip_tests tests/plugin_tests.cpp)
    target_link_libraries(ruffneckk_base_tier_tooltip_tests PRIVATE RuffnecKk::CommonV5)
    target_include_directories(ruffneckk_base_tier_tooltip_tests PRIVATE src)
    target_compile_options(ruffneckk_base_tier_tooltip_tests PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
    add_test(
        NAME ruffneckk.base-tier-tooltip.smoke
        COMMAND ruffneckk_base_tier_tooltip_tests
            "$<TARGET_FILE:ruffneckk_base_tier_tooltip>"
            "${CMAKE_CURRENT_SOURCE_DIR}/config/ruffneckk-base-tier-tooltip.toml"
    )

    # 映射与配置逻辑的纯单元测试：直接编译插件源，不依赖 DLL 或游戏。
    add_executable(ruffneckk_base_tier_tooltip_unit_tests
        tests/base_tier_tests.cpp
        src/config.cpp
        src/items/base_tier.cpp
        src/localization.cpp
        src/tooltip/suffix.cpp
        src/tooltip/ground_label.cpp
    )
    target_link_libraries(ruffneckk_base_tier_tooltip_unit_tests PRIVATE RuffnecKk::BuildPolicy D2RLPluginV5::D2RLPluginV5)
    target_include_directories(ruffneckk_base_tier_tooltip_unit_tests PRIVATE src)
    target_compile_options(ruffneckk_base_tier_tooltip_unit_tests PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
    add_test(
        NAME ruffneckk.base-tier-tooltip.mapping
        COMMAND ruffneckk_base_tier_tooltip_unit_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/config/ruffneckk-base-tier-tooltip.toml"
    )
endif()
