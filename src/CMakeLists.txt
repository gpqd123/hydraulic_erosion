add_library(terrain_erosion_core STATIC
  terrain_erosion.h
  terrain_erosion.cpp
)
add_library(hydraulic_erosion::core ALIAS terrain_erosion_core)

target_compile_features(terrain_erosion_core PUBLIC cxx_std_20)
target_include_directories(terrain_erosion_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# Compile the deterministic Vulkan backend as a separately consumable library.
# Keeping it independent prevents the renderer or CPU benchmark from silently
# becoming a GPU benchmark; a comparison executable must opt into this target.
add_library(erosion_gpu_backend STATIC
  gpu_erosion.h
  gpu_erosion.cpp
)
add_library(hydraulic_erosion::gpu ALIAS erosion_gpu_backend)
target_compile_features(erosion_gpu_backend PUBLIC cxx_std_20)
target_include_directories(erosion_gpu_backend PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(erosion_gpu_backend PUBLIC Vulkan::Vulkan)
add_dependencies(erosion_gpu_backend Shaders)

add_executable(hydraulic_erosion
  main.cpp
  vk_engine.cpp
  vk_engine.h
  terrain_visualization.h
  terrain_visualization.cpp
)

target_compile_features(hydraulic_erosion PRIVATE cxx_std_20)
if(MSVC)
  # Vendored Vulkan headers contain UTF-8 comments. Compile this translation
  # unit as UTF-8 so localized Windows code pages do not produce C4819 noise.
  target_compile_options(hydraulic_erosion PRIVATE /utf-8)
endif()
set_property(
  TARGET hydraulic_erosion
  PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:hydraulic_erosion>"
)

target_include_directories(hydraulic_erosion PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(
  hydraulic_erosion
  PRIVATE
    hydraulic_erosion::core
    erosion_render_support
    vkbootstrap
    imgui
)

# A normal application build must never run with stale SPIR-V files.
add_dependencies(hydraulic_erosion Shaders)

if(BUILD_TESTING)
  add_executable(terrain_erosion_tests terrain_erosion_tests.cpp)
  target_compile_features(terrain_erosion_tests PRIVATE cxx_std_20)
  target_link_libraries(terrain_erosion_tests PRIVATE hydraulic_erosion::core)

  add_test(NAME terrain_erosion_tests COMMAND terrain_erosion_tests)
  set_tests_properties(terrain_erosion_tests PROPERTIES
    LABELS "unit;cpu"
    TIMEOUT 30
  )
endif()

# SDL is a shared library on Windows. Generator expressions make this include
# any future shared runtime dependency without hard-coding a filename.
add_custom_command(TARGET hydraulic_erosion POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy
    $<TARGET_RUNTIME_DLLS:hydraulic_erosion>
    "$<TARGET_FILE_DIR:hydraulic_erosion>"
  COMMAND "${CMAKE_COMMAND}" -E make_directory
    "$<TARGET_FILE_DIR:hydraulic_erosion>/shaders"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    ${SPIRV_BINARY_FILES}
    "$<TARGET_FILE_DIR:hydraulic_erosion>/shaders"
  COMMAND_EXPAND_LISTS
  VERBATIM
)

# Heightmaps are optional today (the application has a procedural fallback),
# but copy the complete asset directory when it exists at configure time.
if(EXISTS "${PROJECT_SOURCE_DIR}/assets")
  add_custom_command(TARGET hydraulic_erosion POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
      "${PROJECT_SOURCE_DIR}/assets"
      "$<TARGET_FILE_DIR:hydraulic_erosion>/assets"
    COMMENT "Staging runtime assets"
    VERBATIM
  )
endif()

install(
  TARGETS hydraulic_erosion
  RUNTIME DESTINATION "bin/$<CONFIG>"
  COMPONENT Runtime
)
