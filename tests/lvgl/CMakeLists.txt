cmake_minimum_required(VERSION 3.20)
project(home_display_test LANGUAGES C CXX)
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_LIST_DIR}/lv_conf.h" CACHE FILEPATH "")
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "")
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "")
add_subdirectory("${ROOT}/managed_components/lvgl__lvgl" lvgl)
set(DISPLAY_FILES
    "${ROOT}/main/dashboard.c" "${ROOT}/main/home_cn.c"
    "${ROOT}/components/home_core/home_core.c"
    "${ROOT}/components/home_gateway/home_gateway.c"
    "${ROOT}/.test-deps/cjson/cJSON.c")
set(DISPLAY_INCLUDES ../usb_stubs
    "${ROOT}/main" "${ROOT}/components/home_core/include"
    "${ROOT}/components/home_gateway/include" "${ROOT}/.test-deps/cjson")
add_executable(test_dashboard ../test_dashboard.c ${DISPLAY_FILES})
target_include_directories(test_dashboard PRIVATE ${DISPLAY_INCLUDES})
target_compile_options(test_dashboard PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(test_dashboard PRIVATE lvgl m)
enable_testing()
add_test(NAME dashboard COMMAND test_dashboard)

if(WIN32 AND MINGW)
    add_executable(HomePreview WIN32 preview.c ${DISPLAY_FILES}
        "${ROOT}/components/home_link/home_link.c"
        "${ROOT}/components/home_remote/home_remote.c"
        "${ROOT}/stm32/src/sensors.c" "${ROOT}/stm32/src/stm32_controller.c")
    target_include_directories(HomePreview PRIVATE ${DISPLAY_INCLUDES} "${ROOT}/stm32/include"
        "${ROOT}/components/home_link/include" "${ROOT}/components/home_remote/include")
    target_compile_options(HomePreview PRIVATE -Wall -Wextra -Werror)
    target_link_options(HomePreview PRIVATE -static -s)
    target_link_libraries(HomePreview PRIVATE lvgl m gdi32 user32)
    add_test(NAME interactive_chain COMMAND HomePreview --self-test)
endif()
