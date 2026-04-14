# === Dependency Build Options ===

# --- minhook ---

add_subdirectory(minhook)

# --- dear_bindings ---

add_library(dear_bindings STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/dcimgui.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/dcimgui_internal.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/dcimgui_nodefaultargfunctions.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/dcimgui_nodefaultargfunctions_internal.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_demo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_draw.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_tables.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_widgets.cpp

        # --- Backends ---

        # OpenGL 3 backend
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends/imgui_impl_opengl3.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/backends/dcimgui_impl_opengl3.cpp

        # Win32 backend
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends/imgui_impl_win32.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/backends/dcimgui_impl_win32.cpp
)

target_include_directories(dear_bindings PUBLIC
        $<BUILD_INTERFACE:${SDL2_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/imgui>

        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/dear_bindings/backends>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends>
)
