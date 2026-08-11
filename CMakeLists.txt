cmake_minimum_required(VERSION 3.25)

project(hydraulic_erosion VERSION 0.1.0 LANGUAGES C CXX)

include(CTest)
include(GNUInstallDirs)

option(EROSION_BUILD_BENCHMARKS "Build the headless CPU benchmark" ON)

set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_program(
  GLSL_VALIDATOR
  NAMES glslangValidator glslangValidator.exe
  HINTS
    "$ENV{VULKAN_SDK}/Bin"
    "$ENV{VULKAN_SDK}/Bin32"
    /usr/bin
    /usr/local/bin
  REQUIRED
  DOC "Path to the Vulkan SDK glslangValidator executable"
)

# Configure vendored dependencies before changing the project's output layout.
# SDL keeps its own build-tree location and is copied beside the application by
# the post-build rule in src/CMakeLists.txt.
add_subdirectory(third_party)

# A stable runtime tree keeps generated resources out of the source tree while
# preserving the layout currently expected by vk_engine.cpp:
#   runtime/bin/<Config>/hydraulic_erosion.exe
#   runtime/shaders/*.spv
#   runtime/assets/*
set(EROSION_RUNTIME_ROOT "${CMAKE_BINARY_DIR}/runtime")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${EROSION_RUNTIME_ROOT}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${EROSION_RUNTIME_ROOT}/lib")

set(EROSION_SHADER_SOURCE_DIR "${PROJECT_SOURCE_DIR}/shaders")
set(EROSION_SHADER_OUTPUT_DIR "${EROSION_RUNTIME_ROOT}/shaders")

file(GLOB_RECURSE GLSL_SOURCE_FILES CONFIGURE_DEPENDS
  "${EROSION_SHADER_SOURCE_DIR}/*.frag"
  "${EROSION_SHADER_SOURCE_DIR}/*.vert"
  "${EROSION_SHADER_SOURCE_DIR}/*.comp"
)
file(GLOB_RECURSE GLSL_INCLUDE_FILES CONFIGURE_DEPENDS
  "${EROSION_SHADER_SOURCE_DIR}/*.glsl"
)
list(SORT GLSL_SOURCE_FILES)
list(SORT GLSL_INCLUDE_FILES)

set(SPIRV_BINARY_FILES)
foreach(GLSL IN LISTS GLSL_SOURCE_FILES)
  file(RELATIVE_PATH GLSL_RELATIVE_PATH "${EROSION_SHADER_SOURCE_DIR}" "${GLSL}")
  set(SPIRV "${EROSION_SHADER_OUTPUT_DIR}/${GLSL_RELATIVE_PATH}.spv")
  get_filename_component(SPIRV_DIRECTORY "${SPIRV}" DIRECTORY)

  add_custom_command(
    OUTPUT "${SPIRV}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${SPIRV_DIRECTORY}"
    COMMAND "${GLSL_VALIDATOR}"
      -V
      --target-env vulkan1.3
      "-I${EROSION_SHADER_SOURCE_DIR}"
      "${GLSL}"
      -o "${SPIRV}"
    DEPENDS "${GLSL}" ${GLSL_INCLUDE_FILES}
    COMMENT "Compiling shader ${GLSL_RELATIVE_PATH}"
    VERBATIM
  )
  list(APPEND SPIRV_BINARY_FILES "${SPIRV}")
endforeach()

add_custom_target(Shaders DEPENDS ${SPIRV_BINARY_FILES})

add_subdirectory(shared)
add_subdirectory(src)

if(EROSION_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()

# Keep runtime resources beside each installed configuration's executables so
# executable-relative shader and asset lookup behaves like the build tree.
install(
  FILES ${SPIRV_BINARY_FILES}
  DESTINATION "bin/$<CONFIG>/shaders"
  COMPONENT Runtime
)
install(
  DIRECTORY "${EROSION_SHADER_SOURCE_DIR}/"
  DESTINATION shaders
  COMPONENT Development
  FILES_MATCHING
    PATTERN "*.comp"
    PATTERN "*.vert"
    PATTERN "*.frag"
    PATTERN "*.glsl"
)
install(
  DIRECTORY "${PROJECT_SOURCE_DIR}/assets/"
  DESTINATION "bin/$<CONFIG>/assets"
  COMPONENT Runtime
  OPTIONAL
)

if(TARGET SDL2)
  install(
    TARGETS SDL2
    RUNTIME DESTINATION "bin/$<CONFIG>"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    COMPONENT Runtime
  )
endif()
