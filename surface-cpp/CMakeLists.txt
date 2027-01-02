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

# nlohmann/json (en-tête unique) : catalogue des formes, puis import/export des scènes
FetchContent_Declare(json
	URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(json)

# ImGuiColorTextEdit (fork goossens) : éditeur de code avec coloration GLSL et marqueurs d'erreur
FetchContent_Declare(textedit
	GIT_REPOSITORY https://github.com/goossens/ImGuiColorTextEdit.git
	GIT_TAG        22dd074d789c425fa9538b639a91e3577e1cdc01
)
FetchContent_MakeAvailable(textedit)   # pas de CMakeLists à la racine : simple téléchargement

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

add_library(textedit STATIC ${textedit_SOURCE_DIR}/TextEditor.cpp)
target_include_directories(textedit PUBLIC ${textedit_SOURCE_DIR})
target_link_libraries(textedit PUBLIC imgui)

# ------------------------------------------------------------------
# Cœur sans OpenGL (transpileur, formes, génération GLSL), partagé avec les tests
# ------------------------------------------------------------------
add_library(surface_core STATIC
	src/core/ExpressionParser.cpp
	src/core/Forms.cpp
	src/core/PositionGLSL.cpp
	src/core/FragmentGLSL.cpp
	src/core/ShaderLibrary.cpp
	src/core/Scene.cpp
	src/core/MeshExport.cpp
	src/core/History.cpp
	src/core/EquationTools.cpp
	src/core/ObjImport.cpp
	src/core/Walk.cpp
	src/core/Favorites.cpp
	src/core/Examples.cpp
	src/core/Curvature.cpp
	src/core/CurvatureLines.cpp
)
target_include_directories(surface_core PUBLIC src)
target_link_libraries(surface_core PUBLIC glm::glm nlohmann_json::nlohmann_json)
target_compile_options(surface_core PRIVATE -Wall -Wextra -Wno-unused-parameter)

# ------------------------------------------------------------------
# Application
# ------------------------------------------------------------------
add_executable(surface
	src/main.cpp
	src/app/App.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/render/ImplicitMesher.cpp
	src/ui/SurfacePanel.cpp
	src/ui/ShaderEditor.cpp
	src/ui/ShaderGallery.cpp
	src/render/ShaderThumbnails.cpp
	src/app/AppDocument.cpp
	src/app/AppVideo.cpp
	src/app/FileDialog.cpp
	src/render/VideoRecorder.cpp
	src/render/SceneHelpers.cpp
	src/render/WalkRenderer.cpp
	src/app/AppWalk.cpp
	src/app/AppCurvature.cpp
)
target_link_libraries(surface PRIVATE surface_core imgui textedit glfw PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(surface PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
target_compile_options(surface PRIVATE -Wall -Wextra -Wno-unused-parameter)

# ------------------------------------------------------------------
# Tests : ctest --test-dir build
# ------------------------------------------------------------------
enable_testing()
add_executable(test_expression_parser tests/test_expression_parser.cpp)
target_link_libraries(test_expression_parser PRIVATE surface_core)
target_compile_definitions(test_expression_parser PRIVATE SURFACE_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
add_test(NAME expression_parser COMMAND test_expression_parser)

add_executable(test_forms_compile
	tests/test_forms_compile.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/render/ImplicitMesher.cpp
)
target_link_libraries(test_forms_compile PRIVATE surface_core glfw PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(test_forms_compile PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
add_test(NAME forms_compile COMMAND test_forms_compile)

add_executable(test_shader_library tests/test_shader_library.cpp)
target_link_libraries(test_shader_library PRIVATE surface_core)
target_compile_definitions(test_shader_library PRIVATE SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME shader_library COMMAND test_shader_library)

add_executable(test_scene tests/test_scene.cpp)
target_link_libraries(test_scene PRIVATE surface_core)
target_compile_definitions(test_scene PRIVATE SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME scene COMMAND test_scene)

add_executable(test_gpu_export
	tests/test_gpu_export.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/render/ImplicitMesher.cpp
	src/render/VideoRecorder.cpp
)
target_link_libraries(test_gpu_export PRIVATE surface_core glfw PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(test_gpu_export PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
add_test(NAME gpu_export COMMAND test_gpu_export)

add_executable(test_implicit
	tests/test_implicit.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/render/ImplicitMesher.cpp
)
target_link_libraries(test_implicit PRIVATE surface_core glfw PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(test_implicit PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
add_test(NAME implicit COMMAND test_implicit)

add_executable(test_gallery
	tests/test_gallery.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/render/ImplicitMesher.cpp
	src/render/ShaderThumbnails.cpp
)
target_link_libraries(test_gallery PRIVATE surface_core glfw PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(test_gallery PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
add_test(NAME gallery COMMAND test_gallery)

add_executable(test_curvature
	tests/test_curvature.cpp
	src/gl/ShaderProgram.cpp
	src/render/OrbitCamera.cpp
	src/render/SurfaceMesh.cpp
	src/render/ImplicitMesher.cpp
)
target_link_libraries(test_curvature PRIVATE surface_core glfw PkgConfig::EPOXY OpenGL::GL)
target_compile_definitions(test_curvature PRIVATE
	SURFACE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
	SURFACE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
)
add_test(NAME curvature COMMAND test_curvature)

add_executable(test_editor tests/test_editor.cpp src/ui/ShaderEditor.cpp)
target_link_libraries(test_editor PRIVATE surface_core textedit imgui)
add_test(NAME editor COMMAND test_editor)

add_executable(test_ui tests/test_ui.cpp)
target_include_directories(test_ui PRIVATE src)
target_link_libraries(test_ui PRIVATE imgui)
add_test(NAME ui COMMAND test_ui)

add_executable(test_walk tests/test_walk.cpp)
target_link_libraries(test_walk PRIVATE surface_core)
add_test(NAME walk COMMAND test_walk)
