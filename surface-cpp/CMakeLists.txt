cmake_minimum_required(VERSION 3.20)
project(surface LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# ------------------------------------------------------------------
# Dépendances système (apt) : libglfw3-dev libglm-dev libepoxy-dev
# ------------------------------------------------------------------
find_package(glfw3 3.3 REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(EPOXY REQUIRED IMPORTED_TARGET epoxy)

# ------------------------------------------------------------------
# Dear ImGui (branche docking), téléchargé une fois par CMake
# ------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(imgui
	GIT_REPOSITORY https://github.com/ocornut/imgui.git
	GIT_TAG        v1.92.9b-docking
	GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
	${imgui_SOURCE_DIR}/imgui.cpp
	${imgui_SOURCE_DIR}/imgui_draw.cpp
	${imgui_SOURCE_DIR}/imgui_tables.cpp
	${imgui_SOURCE_DIR}/imgui_widgets.cpp
	${imgui_SOURCE_DIR}/imgui_demo.cpp
	${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
	${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
	${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC
	${imgui_SOURCE_DIR}
	${imgui_SOURCE_DIR}/backends
	${imgui_SOURCE_DIR}/misc/cpp
)
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

# ------------------------------------------------------------------
# Application
# ------------------------------------------------------------------
add_executable(surface
	src/main.cpp
	src/app/App.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/ui/SurfacePanel.cpp
)
target_include_directories(surface PRIVATE src)
target_link_libraries(surface PRIVATE imgui glfw glm::glm PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(surface PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)
target_compile_options(surface PRIVATE -Wall -Wextra -Wno-unused-parameter)
