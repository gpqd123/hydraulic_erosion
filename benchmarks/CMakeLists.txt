add_executable(erosion_cpu_benchmark cpu_benchmark.cpp)

target_compile_features(erosion_cpu_benchmark PRIVATE cxx_std_20)
target_link_libraries(erosion_cpu_benchmark PRIVATE hydraulic_erosion::core)
target_compile_definitions(
  erosion_cpu_benchmark
  PRIVATE EROSION_PROJECT_VERSION="${PROJECT_VERSION}"
)

add_executable(
  erosion_cpu_scalability_benchmark
  "${PROJECT_SOURCE_DIR}/src/terrain_erosion_benchmark.cpp"
)
target_compile_features(erosion_cpu_scalability_benchmark PRIVATE cxx_std_20)
target_link_libraries(erosion_cpu_scalability_benchmark PRIVATE hydraulic_erosion::core)

add_executable(
  erosion_gpu_benchmark
  "${PROJECT_SOURCE_DIR}/src/gpu_erosion_benchmark.cpp"
)
target_compile_features(erosion_gpu_benchmark PRIVATE cxx_std_20)
target_link_libraries(
  erosion_gpu_benchmark
  PRIVATE
    hydraulic_erosion::gpu
    Vulkan::Vulkan
)
add_dependencies(erosion_gpu_benchmark Shaders)
set_property(
  TARGET erosion_gpu_benchmark
  PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:erosion_gpu_benchmark>"
)


add_custom_command(TARGET erosion_gpu_benchmark POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory
    "$<TARGET_FILE_DIR:erosion_gpu_benchmark>/shaders"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${EROSION_SHADER_OUTPUT_DIR}/erosion_deterministic.comp.spv"
    "$<TARGET_FILE_DIR:erosion_gpu_benchmark>/shaders/erosion_deterministic.comp.spv"
  VERBATIM
)

if(BUILD_TESTING)
  add_test(
    NAME erosion_cpu_benchmark_smoke
    COMMAND erosion_cpu_benchmark
      --size 32
      --steps 60
      --warmup 0
      --repetitions 1
      --max-droplets 128
      --spawn-rate 120
      --output "${CMAKE_CURRENT_BINARY_DIR}/cpu_benchmark_smoke.csv"
  )
  set_tests_properties(erosion_cpu_benchmark_smoke PROPERTIES
    LABELS "benchmark;cpu;smoke"
    TIMEOUT 30
  )

  add_test(
    NAME erosion_cpu_scalability_benchmark_smoke
    COMMAND erosion_cpu_scalability_benchmark
      --frames 2
      --warmup 1
      --repetitions 1
      --csv "${CMAKE_CURRENT_BINARY_DIR}/cpu_scalability_benchmark_smoke.csv"
  )
  set_tests_properties(erosion_cpu_scalability_benchmark_smoke PROPERTIES
    LABELS "benchmark;cpu;smoke"
    TIMEOUT 30
  )

  add_test(
    NAME erosion_gpu_benchmark_verify
    COMMAND erosion_gpu_benchmark
      --size 32
      --droplets 16
      --steps 60
      --warmup 0
      --repetitions 2
      --seed 1
      --verify
      --shader "${EROSION_SHADER_OUTPUT_DIR}/erosion_deterministic.comp.spv"
      --csv "${CMAKE_CURRENT_BINARY_DIR}/gpu_benchmark_verify.csv"
  )
  set_tests_properties(erosion_gpu_benchmark_verify PROPERTIES
    LABELS "gpu;integration"
    TIMEOUT 90
    WORKING_DIRECTORY "$<TARGET_FILE_DIR:erosion_gpu_benchmark>"
    RESOURCE_LOCK erosion_vulkan_gpu
  )

  add_test(
    NAME erosion_gpu_benchmark_validation
    COMMAND erosion_gpu_benchmark
      --size 32
      --droplets 16
      --steps 60
      --warmup 0
      --repetitions 2
      --seed 1
      --verify
      --validation
      --shader "${EROSION_SHADER_OUTPUT_DIR}/erosion_deterministic.comp.spv"
    CONFIGURATIONS Debug
  )
  set_tests_properties(erosion_gpu_benchmark_validation PROPERTIES
    LABELS "gpu;integration;smoke;validation"
    TIMEOUT 90
    WORKING_DIRECTORY "$<TARGET_FILE_DIR:erosion_gpu_benchmark>"
    RESOURCE_LOCK erosion_vulkan_gpu
  )
endif()

install(
  TARGETS erosion_cpu_benchmark erosion_cpu_scalability_benchmark erosion_gpu_benchmark
  RUNTIME DESTINATION "bin/$<CONFIG>"
  COMPONENT Runtime
)
