cmake_minimum_required(VERSION 3.20)
project(demons_souls_nx2 C CXX)

set(PS3RECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../deps/ps3recomp" CACHE PATH "")
set(RECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lifted/recompiled" CACHE PATH "")
set(SPU_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lifted/spu" CACHE PATH "")
set(PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../deps/demons-souls-recomp/project" CACHE PATH "")
set(GLSLANG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../glslang-hlsl-libs" CACHE PATH "")
set(GLSLANG_INC "${CMAKE_CURRENT_SOURCE_DIR}/../deps/glslang" CACHE PATH "")

add_compile_definitions(__SWITCH__ __SWITCH2__)
add_compile_options(-include "${CMAKE_CURRENT_SOURCE_DIR}/include/nx2_posix_fix.h")
# Compatibility include paths for the selected glslang checkout.
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/glslang_compat/glslang")
file(REMOVE "${CMAKE_BINARY_DIR}/glslang_compat/glslang/Include"
            "${CMAKE_BINARY_DIR}/glslang_compat/glslang/Public"
            "${CMAKE_BINARY_DIR}/glslang_compat/glslang/SPIRV")
file(CREATE_LINK "${GLSLANG_INC}/glslang/Include" "${CMAKE_BINARY_DIR}/glslang_compat/glslang/Include" SYMBOLIC)
file(CREATE_LINK "${GLSLANG_INC}/glslang/Public" "${CMAKE_BINARY_DIR}/glslang_compat/glslang/Public" SYMBOLIC)
file(CREATE_LINK "${GLSLANG_INC}/SPIRV" "${CMAKE_BINARY_DIR}/glslang_compat/glslang/SPIRV" SYMBOLIC)
include_directories(BEFORE
    "${CMAKE_BINARY_DIR}/glslang_compat"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/SDL2"
)

set(PS3RECOMP_RSX_VULKAN ON CACHE BOOL "" FORCE)
set(PS3RECOMP_FFMPEG_RUNTIME OFF CACHE BOOL "" FORCE)
set(PS3RECOMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PS3RECOMP_VULKAN_INCLUDE_DIR "/opt/devkitpro/portlibs/switch2/include" CACHE PATH "" FORCE)

set(SDL2_FOUND TRUE)
set(SDL2_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(SDL2_LIBRARIES "")


add_subdirectory("${PS3RECOMP_DIR}" ps3recomp_sdk)
set_source_files_properties("${PS3RECOMP_DIR}/libs/video/rsx_shader_spirv.cpp" PROPERTIES COMPILE_DEFINITIONS PS3RECOMP_HAVE_SPIRV_TRANSLATION=1)
target_include_directories(ps3recomp_runtime PRIVATE "${GLSLANG_INC}")
set(_nx2_fx "${PS3RECOMP_DIR}/runtime/spu/spu_fx_gen.inc")
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../lifted/spu_fx_gen.inc" AND NOT EXISTS "${PS3RECOMP_DIR}/runtime/spu/spu_fx_gen.inc")
    message(FATAL_ERROR "Missing lifted/spu_fx_gen.inc: generate it locally from your own game code. See BUILDING.md.")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../lifted/spu_fx_gen.inc")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/spu_gen")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../lifted/spu_fx_gen.inc" "${CMAKE_BINARY_DIR}/spu_gen/spu_fx_gen.inc" COPYONLY)
    target_include_directories(ps3recomp_runtime BEFORE PRIVATE "${CMAKE_BINARY_DIR}/spu_gen")
endif()




file(GLOB RECOMP_SOURCES "${RECOMP_DIR}/*.c" "${RECOMP_DIR}/*.cpp")
file(GLOB SPU_LIFTED "${SPU_DIR}/*/spu_recomp.c")
set(SPU_SOURCES ${SPU_LIFTED})
foreach(gen spu_workloads.c jobmods_register.c)
    if(EXISTS "${SPU_DIR}/${gen}")
        list(APPEND SPU_SOURCES "${SPU_DIR}/${gen}")
    endif()
endforeach()

set(DS_RUNNER "${PS3RECOMP_DIR}/runtime/ppu/tests/boot_main.cpp")
set_source_files_properties(${DS_RUNNER} PROPERTIES COMPILE_DEFINITIONS "main=ds_boot_main")

add_executable(demons_souls_nx2
    src/nx2_main.cpp
    src/nx2_platform.c
    src/nx2_env.c
    src/nx2_clock_v26.c
    src/nx2_ppu_native.cpp
    src/nx2_des_threads.c
    src/nx2_overlay.c
    ppu_hle_nids.cpp
    "${GLSLANG_INC}/StandAlone/ResourceLimits.cpp"
    "${GLSLANG_INC}/glslang/OSDependent/Unix/ossource.cpp"
    ${DS_RUNNER}
    ${PROJECT_DIR}/stubs.cpp
    ${PROJECT_DIR}/ds_guest_setjmp.cpp
    ${PROJECT_DIR}/ds_boss_rush.cpp
    ${PROJECT_DIR}/ds_trophies.cpp
    ${PROJECT_DIR}/ds_modmenu.cpp
    ${PROJECT_DIR}/ds_modmenu_ui.cpp
    ${PROJECT_DIR}/ds_modmenu_world.cpp
    ${PROJECT_DIR}/ds_modmenu_items.cpp
    ${PROJECT_DIR}/ds_modmenu_spawnpage.cpp
    ${PROJECT_DIR}/ds_modmenu_spawn.cpp
    ${PROJECT_DIR}/ds_coop.cpp
    ${PROJECT_DIR}/ds_coop_server.cpp
    ${PROJECT_DIR}/ds_upnp.cpp
    ${PROJECT_DIR}/ds_joincode.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_loader.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_hle.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_fs.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_sysprx.cpp
    ${PS3RECOMP_DIR}/runtime/spu/spu_dispatch_mt.c
    ${PS3RECOMP_DIR}/runtime/spu/spu_draw_hook.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/nx2_des_cull.c
    ${RECOMP_SOURCES}
    ${SPU_SOURCES}
)

target_include_directories(demons_souls_nx2 PRIVATE
    ${RECOMP_DIR}
    ${PS3RECOMP_DIR}/include
    ${PS3RECOMP_DIR}/runtime/ppu
    ${PS3RECOMP_DIR}/runtime/spu
    ${PS3RECOMP_DIR}/runtime/memory
    ${PS3RECOMP_DIR}/libs/video
    ${PS3RECOMP_DIR}/libs/font
    ${PROJECT_DIR}
    ${GLSLANG_INC}
    /opt/devkitpro/portlibs/switch2/include
    /opt/devkitpro/libounce/include
)

set_source_files_properties(${SPU_SOURCES} PROPERTIES
    INCLUDE_DIRECTORIES "${PS3RECOMP_DIR}/runtime/spu"
    COMPILE_DEFINITIONS SPU_USE_DISPATCH_MT)

target_compile_options(demons_souls_nx2 PRIVATE -O1 -fno-strict-aliasing)
# Lifted SPU code is decode-hot and was left at the target-wide -O1.
set_source_files_properties(${SPU_SOURCES} PROPERTIES COMPILE_OPTIONS "-O3;-fno-math-errno;-fno-trapping-math")
# Lifted PPU was -O1. Last -O wins.
set_source_files_properties(${RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "-O2;-fno-math-errno;-fno-trapping-math")
set_property(SOURCE
    "${PS3RECOMP_DIR}/libs/video/rsx_draw_engine.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_vulkan_backend.c"
    TARGET_DIRECTORY ps3recomp_runtime
    APPEND PROPERTY COMPILE_OPTIONS "-O3;-fno-math-errno;-fno-trapping-math")
target_link_libraries(demons_souls_nx2 PRIVATE
    ps3recomp_runtime
    ${GLSLANG_DIR}/libglslang.a
    ${GLSLANG_DIR}/libSPIRV.a
    ${GLSLANG_DIR}/libMachineIndependent.a
    ${GLSLANG_DIR}/libGenericCodeGen.a
    ${GLSLANG_DIR}/libOGLCompiler.a
    vulkan
    ounce
)

set_source_files_properties(${PS3RECOMP_DIR}/runtime/spu/spu_draw_hook.c PROPERTIES COMPILE_OPTIONS "-O3;-fno-math-errno;-fno-trapping-math")

# v27: the native PPU hooks as liartes builds them (no fused multiply-adds, wrapping ints).
set_source_files_properties(src/nx2_ppu_native.cpp PROPERTIES COMPILE_OPTIONS "-O2;-fwrapv;-ffp-contract=off;-fno-math-errno;-fno-trapping-math")
# v27: runtime files that were left at the target-wide -O1.
set_source_files_properties(
    src/nx2_platform.c src/nx2_clock_v26.c src/nx2_des_cull.c src/nx2_des_threads.c src/nx2_env.c src/nx2_main.cpp src/nx2_overlay.c
    ${DS_RUNNER}
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_loader.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_hle.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_fs.cpp
    ${PS3RECOMP_DIR}/runtime/ppu/ppu_sysprx.cpp
    ${PS3RECOMP_DIR}/runtime/spu/spu_dispatch_mt.c
    ppu_hle_nids.cpp
    PROPERTIES COMPILE_OPTIONS "-O2;-fno-math-errno;-fno-trapping-math")
# v27: hot runtime files to -O3 (the runtime keeps -ffp-contract=off).
set_property(SOURCE
    "${PS3RECOMP_DIR}/libs/video/cellGcmSys.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_dispatch.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_vertex_compact.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_vertex_fetch.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_texture_layout.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_commands.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_fp_decompiler.c"
    "${PS3RECOMP_DIR}/libs/video/rsx_vp_decompiler.c"
    "${PS3RECOMP_DIR}/runtime/spu/spu_channels.c"
    "${PS3RECOMP_DIR}/runtime/spu/spu_workload.c"
    "${PS3RECOMP_DIR}/runtime/spu/spurs_job.c"
    "${PS3RECOMP_DIR}/runtime/spu/spu_coherency.c"
    "${PS3RECOMP_DIR}/runtime/spu/spurs_policy.c"
    "${PS3RECOMP_DIR}/libs/spurs/cellSpurs.c"
    "${PS3RECOMP_DIR}/libs/spurs/cellSpursJq.c"
    "${PS3RECOMP_DIR}/libs/spurs/spurs_taskset.c"
    "${PS3RECOMP_DIR}/libs/spurs/spurs_pm.c"
    "${PS3RECOMP_DIR}/libs/sync/cellSync.c"
    "${PS3RECOMP_DIR}/runtime/syscalls/lv2_lock_line.c"
    TARGET_DIRECTORY ps3recomp_runtime
    APPEND PROPERTY COMPILE_OPTIONS "-O3;-fno-math-errno;-fno-trapping-math")
# v27: lock-free getenv cache (src/nx2_env.c, from liartes nx_env.c).
target_link_options(demons_souls_nx2 PRIVATE -Wl,--wrap=getenv,--wrap=setenv,--wrap=unsetenv,--wrap=putenv)
