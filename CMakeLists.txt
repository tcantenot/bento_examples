cmake_minimum_required(VERSION 3.10)
project(BentoExamples)

set(SRC_DIR "src")

# 2-panel layout example
add_executable(two_panel_layout ${SRC_DIR}/two_panel_layout.c ${SRC_DIR}/bento.h)
target_include_directories(two_panel_layout PRIVATE ${CMAKE_SOURCE_DIR})
set_property(TARGET two_panel_layout PROPERTY C_STANDARD 99)
if(MSVC)
    target_compile_options(two_panel_layout PRIVATE /W4 /WX)
endif()

# 3-panel layout with splitter example
add_executable(three_panel_layout_with_splitter ${SRC_DIR}/three_panel_layout_with_splitter.c ${SRC_DIR}/bento.h)
target_include_directories(three_panel_layout_with_splitter PRIVATE ${CMAKE_SOURCE_DIR})
set_property(TARGET three_panel_layout_with_splitter PROPERTY C_STANDARD 99)
if(MSVC)
    target_compile_options(three_panel_layout_with_splitter PRIVATE /W4 /WX)
endif()

# ImBento - Bento + Dear ImGui example

set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/third_party/imgui")
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)
set_source_files_properties(${IMGUI_SOURCES} PROPERTIES COMPILE_FLAGS "/W0")

add_executable(im_bento ${SRC_DIR}/im_bento.cpp ${SRC_DIR}/bento.h ${IMGUI_SOURCES})

target_include_directories(im_bento PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${CMAKE_SOURCE_DIR}
)

set_property(TARGET im_bento PROPERTY CXX_STANDARD 20)
target_compile_definitions(im_bento PRIVATE UNICODE _UNICODE)

target_link_libraries(im_bento
    d3d11
    dxgi
    d3dcompiler
    user32
    gdi32
    imm32
    ole32
    oleaut32
)

set_target_properties(im_bento PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS")

# Setup "Edit and continue for MSVC"
if(MSVC)
    target_compile_options(im_bento PRIVATE
      /W4
      /WX
      $<$<CONFIG:Debug>:/ZI /Od>
    )

    target_link_options(im_bento PRIVATE
      $<$<CONFIG:Debug>:/DEBUG>
    )
endif()
