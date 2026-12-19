cmake_minimum_required(VERSION 3.28)
project(SpaceGame LANGUAGES CXX C)

set(OUTPUT_DIR ${OUTPUT_DIR}/bin)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/modules/")

if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W3 /bigobj /we4183 /we4715 /SUBSYSTEM:WINDOWS")
endif()

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fpermissive -Wall -Wextra -Werror=return-type -pedantic -Wno-unused-parameter -fsanitize=thread")
endif()

set(CMAKE_VERBOSE_MAKEFILE ON) 


if(APPLE)
    link_directories(${CMAKE_SOURCE_DIR}/lib/macos)
endif(APPLE)

find_library(COCOA_LIBRARY Cocoa)
find_library(IOKIT_LIBRARY IOKit)


if(APPLE)
set(Vulkan_LIBRARY     "/Users/willow/VulkanSDK/1.4.321.0/macOS/lib/libVulkan.dylib")
set(Vulkan_INCLUDE_DIR "/Users/willow/VulkanSDK/1.4.321.0/macOS/include")
set(VK_ICD_FILENAMES   "/Users/willow/VulkanSDK/1.4.321.0/macOS/share/vulkan/icd.d/MoltenVK_icd.json")
set(VK_LAYER_PATH,     "/Users/willow/VulkanSDK/1.4.321.0/macOS/share/vulkan/explicit_layer.d")
endif(APPLE)

if(WIN32)
set(Vulkan_LIBRARY     "C:/VulkanSDK/1.4.328.1/Lib/vulkan-1.lib")
set(Vulkan_INCLUDE_DIR "C:/VulkanSDK/1.4.328.1/Include")
endif(WIN32)
set(VK_LOADER_DEBUG,   all)

find_package(Vulkan REQUIRED)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_VULKAN_STATIC OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_INCLUDE_NONE ON CACHE BOOL "" FORCE)

include(FetchContent)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
message("Fetching glfw")
FetchContent_MakeAvailable(glfw)

find_package(OpenGL REQUIRED)

# find_package(Freetype REQUIRED)
include_directories(${FREETYPE_INCLUDE_DIR})


include_directories("include/steam")
include_directories("include/soloud/include")

add_library(STB "include/stb_image.cpp")
# fucking glob wont work kms
add_library(Lua "include/lua/src/lapi.c" "include/lua/src/lauxlib.c" "include/lua/src/lbaselib.c" "include/lua/src/lcode.c" "include/lua/src/lcorolib.c" "include/lua/src/lctype.c" "include/lua/src/ldblib.c" "include/lua/src/ldebug.c" "include/lua/src/ldo.c" "include/lua/src/ldump.c" "include/lua/src/lfunc.c" "include/lua/src/lgc.c" "include/lua/src/linit.c" "include/lua/src/liolib.c" "include/lua/src/llex.c" "include/lua/src/lmathlib.c" "include/lua/src/lmem.c" "include/lua/src/loadlib.c" "include/lua/src/lobject.c" "include/lua/src/lopcodes.c" "include/lua/src/loslib.c" "include/lua/src/lparser.c" "include/lua/src/lstate.c" "include/lua/src/lstring.c" "include/lua/src/lstrlib.c" "include/lua/src/ltable.c" "include/lua/src/ltablib.c" "include/lua/src/ltm.c" "include/lua/src/lua.c" "include/lua/src/luac.c" "include/lua/src/lundump.c" "include/lua/src/lutf8lib.c" "include/lua/src/lvm.c" "include/lua/src/lzio.c")
target_include_directories(Lua SYSTEM PUBLIC "include/lua/src")


add_library(SoLoud  "include/soloud/src/core/soloud_audiosource.cpp" "include/soloud/src/core/soloud_bus.cpp" "include/soloud/src/core/soloud_core_3d.cpp" "include/soloud/src/core/soloud_core_basicops.cpp" "include/soloud/src/core/soloud_core_faderops.cpp" "include/soloud/src/core/soloud_core_filterops.cpp" "include/soloud/src/core/soloud_core_getters.cpp" "include/soloud/src/core/soloud_core_setters.cpp" "include/soloud/src/core/soloud_core_voicegroup.cpp" "include/soloud/src/core/soloud_core_voiceops.cpp" "include/soloud/src/core/soloud_fader.cpp" "include/soloud/src/core/soloud_fft_lut.cpp" "include/soloud/src/core/soloud_fft.cpp" "include/soloud/src/core/soloud_file.cpp" "include/soloud/src/core/soloud_filter.cpp" "include/soloud/src/core/soloud_misc.cpp" "include/soloud/src/core/soloud_queue.cpp" "include/soloud/src/core/soloud_thread.cpp" "include/soloud/src/core/soloud.cpp" "include/soloud/src/backend/miniaudio/soloud_miniaudio.cpp" "include/soloud/src/audiosource/wav/dr_impl.cpp" "include/soloud/src/audiosource/wav/soloud_wav.cpp" "include/soloud/src/audiosource/wav/soloud_wavstream.cpp" "include/soloud/src/audiosource/wav/stb_vorbis.c"
)
target_include_directories(SoLoud SYSTEM PUBLIC "include/soloud/src")
target_include_directories(SoLoud SYSTEM PUBLIC "include/soloud/include")

target_compile_definitions(SoLoud PUBLIC WITH_MINIAUDIO)

option(TRACY_ENABLE "" ON)
option(TRACY_ON_DEMAND "" ON)
FetchContent_Declare( 
    tracy
    GIT_REPOSITORY  https://github.com/wolfpld/tracy.git 
    GIT_TAG         v0.13.1
    GIT_SHALLOW     TRUE
    GIT_PROGRESS    TRUE
) 
FetchContent_MakeAvailable(tracy)



# Include Jolt
FetchContent_Declare(
        JoltPhysics
        GIT_REPOSITORY "https://github.com/jrouwe/JoltPhysics"
        GIT_TAG "v5.5.0"
		SOURCE_SUBDIR "Build"
)
FetchContent_MakeAvailable(JoltPhysics)

# for testing
FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.14.0
)

FetchContent_MakeAvailable(Catch2)

target_compile_options(Jolt PRIVATE "-frtti" )

set_property(TARGET Jolt PROPERTY
  MSVC_RUNTIME_LIBRARY "MultiThreadedDebugDLL")

target_compile_options(Jolt PRIVATE "-frtti")

set(CMAKE_XCODE_ATTRIBUTE_DEBUG_INFORMATION_FORMAT "dwarf-with-dsym")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g")

include_directories(src)

include_directories(include)


include_directories(include/imgui)

# include(tracy/public/tracy/tracy.hpp)

add_library(SpaceGame 

src/graphics/vulkan.cpp
src/graphics/color.cpp

src/helper/file-helper.cpp
src/helper/block-helper.cpp

src/actor/construction.cpp

)



add_executable(SpaceGameApp
src/main.cpp

src/engine/game-application.cpp

include/imgui/imgui.h
include/imgui/imgui.cpp

include/imgui/imgui_demo.cpp
include/imgui/imgui_draw.cpp
include/imgui/imgui_widgets.cpp
include/imgui/imgui_tables.cpp

include/imgui/backends/imgui_impl_vulkan.cpp
include/imgui/backends/imgui_impl_glfw.cpp
)

# if(APPLE)
# add_library(SteamNetworking "lib/macos/libGameNetworkingSockets.dylib")
# endif()

list(APPEND LINKED_LIBRARIES Lua glfw STB Vulkan::Headers Jolt TracyClient SoLoud)
if(OSX)
list(APPEND LINKED_LIBRARIES ${COCOA_LIBRARY} ${IOKIT_LIBRARY})
endif(OSX)

include(CTest)
# add_executable(SpaceGameTest src/test.cpp)

if(APPLE)
link_directories(lib/macos)
endif()

if(WIN32)
link_directories(lib/win)
endif()


if(WIN32)
add_library(GameNetworkingSockets STATIC IMPORTED)
set_target_properties(GameNetworkingSockets PROPERTIES
    IMPORTED_LOCATION "${CMAKE_CURRENT_LIST_DIR}/build/Debug/GameNetworkingSockets.lib"
)
endif()



target_include_directories(SpaceGame PUBLIC ${JoltPhysics_SOURCE_DIR})
target_compile_features(SpaceGame PRIVATE cxx_std_23 )
target_link_libraries(SpaceGame PUBLIC ${LINKED_LIBRARIES})
if(WIN32)
    target_link_libraries(SpaceGame PUBLIC GameNetworkingSockets)
endif()

target_compile_features(SpaceGameApp PRIVATE cxx_std_23 )
target_link_libraries(SpaceGameApp PUBLIC SpaceGame)
if(WIN32)
    target_link_options(SpaceGameApp PRIVATE "-mwindows")
endif()

add_executable(SpaceGameTest src/test.cpp)
target_compile_features(SpaceGameTest PRIVATE cxx_std_23 )
target_link_libraries(SpaceGameTest PUBLIC SpaceGame Catch2::Catch2WithMain)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(SpaceGameTest)
# important for windows

# target_compile_features(SpaceGameTest PRIVATE cxx_std_20 )
# target_link_libraries(SpaceGameTest PUBLIC ${LINKED_LIBRARIES} Catch2::Catch2WithMain)
# add_test(NAME SpaceGameTest
# COMMAND SpaceGameTest)

add_custom_target(SHADERS)


if(WIN32)
    set(OUTPUT_DIR "${CMAKE_BINARY_DIR}/Debug")
endif(WIN32)
if(LINUX)
    set(OUTPUT_DIR "${CMAKE_BINARY_DIR}")
endif()
if(APPLE)
    set(OUTPUT_DIR "${CMAKE_BINARY_DIR}")
endif(APPLE)

# add_custom_target(Assets
#     COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_LIST_DIR}/assets ${OUTPUT_DIR}
# )
# add_dependencies(SpaceGame Assets)

macro(compile_shader_frag shader_path) 
    add_custom_command(
        OUTPUT "${OUTPUT_DIR}/shaders/compiled/${shader_path}_frag.spv"
        COMMAND glslc "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.frag" -o "${OUTPUT_DIR}/shaders/compiled/${shader_path}_frag.spv" -g
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.frag"
    )
    list(APPEND SHADER_OUTPUTS "${OUTPUT_DIR}/shaders/compiled/${shader_path}_frag.spv")
    list(APPEND SHADER_SOURCES "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.frag")
endmacro()

macro(compile_shader_vert shader_path) 
    add_custom_command(
        OUTPUT "${OUTPUT_DIR}/shaders/compiled/${shader_path}_vert.spv"
        COMMAND glslc "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.vert" -o "${OUTPUT_DIR}/shaders/compiled/${shader_path}_vert.spv" -g
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.vert"
    )
    list(APPEND SHADER_OUTPUTS "${OUTPUT_DIR}/shaders/compiled/${shader_path}_vert.spv")
    list(APPEND SHADER_SOURCES "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.vert")
endmacro()

macro(compile_shader shader_path)
    compile_shader_frag(${shader_path})
     compile_shader_vert(${shader_path})

     if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}_shadow.frag")
        compile_shader_frag(${shader_path}_shadow)
     endif()
    
endmacro()

macro(compile_shader_compute shader_path)
    add_custom_command(
        OUTPUT "${OUTPUT_DIR}/shaders/compiled/${shader_path}_comp.spv"
        COMMAND glslc "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.comp" -o "${OUTPUT_DIR}/shaders/compiled/${shader_path}_comp.spv"
        DEPENDS "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.comp"
    )
    list(APPEND SHADER_OUTPUTS "${OUTPUT_DIR}/shaders/compiled/${shader_path}_comp.spv")
    list(APPEND SHADER_SOURCES "${CMAKE_CURRENT_LIST_DIR}/assets/shaders/${shader_path}.comp")
endmacro()


message("output dir: ${OUTPUT_DIR}")

compile_shader("lit")
compile_shader("unlit")
compile_shader("lit_dither")
compile_shader("terrain")
compile_shader_frag("terrain_shadow")
compile_shader("terrain-debug")
compile_shader("ui")
compile_shader("debug")
compile_shader("skybox")
compile_shader("construction")
compile_shader("particle")

compile_shader("shadow_test")

compile_shader_compute("dither")

add_custom_target(SpaceGame_Shaders DEPENDS ${SHADER_OUTPUTS} SOURCES ${SHADER_SOURCES})
# add_dependencies(SpaceGame_Shaders Assets)
add_dependencies(SpaceGame SpaceGame_Shaders)