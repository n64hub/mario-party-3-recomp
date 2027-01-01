# Mario Party 3: Recompiled: the recompiled game (RecompiledFuncs/, from tools/recompile.sh), the patches over it
# (patches/, PatchesLib), and RecompFrontend's launcher and menus on RT64. The desktop program, and with Emscripten
# (emcmake cmake; tools/build_web.sh) the page, MarioParty3Recompiled.html, through lib/N64Recomp-browser/frontend
# (docs/web.md).
cmake_minimum_required(VERSION 3.20)

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum OS X deployment version")
endif()

project(MarioParty3Recompiled LANGUAGES C CXX)
set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-everything /W4")
endif()

# Opt out of constexpr mutex constructor on windows to prevent vcruntime mismatch crashes
if (WIN32)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR")
endif()

if (APPLE)
    enable_language(OBJC OBJCXX)
endif()

if (CMAKE_VERSION VERSION_GREATER_EQUAL "3.24.0")
    cmake_policy(SET CMP0135 NEW)
endif()

if (EMSCRIPTEN)
    # Threads are pthreads (SharedArrayBuffer), and the runtime ends a game thread by throwing. -msimd128 is the web's
    # -march=nehalem: wasm SIMD, which every browser with WebGPU has, for hlslpp's wasm backend and the
    # auto-vectorizer. -mtail-call is wasm's tail calls: with it the recompiled code's jumps to other functions are
    # return_calls (N64Recomp-web's RECOMP_TAIL_CALL), not calls that grow the stack (N64Recomp-browser's README, "What
    # the build needs").
    add_compile_options(-pthread -fwasm-exceptions -msimd128 -mtail-call)
    # With -msimd128 xxHash would take its NEON path through Emscripten's arm_neon.h, which it includes inside its
    # extern "C", where the C++ headers that reaches don't compile. XXH_HAS_INCLUDE is used for nothing else.
    add_compile_options("-DXXH_HAS_INCLUDE(x)=0")
    add_link_options(-pthread -fwasm-exceptions -mtail-call)
    # ccache when it is on PATH, hitting across checkouts (its header says how).
    include(${CMAKE_SOURCE_DIR}/lib/N64Recomp-browser/frontend/build_speed.cmake)
    # The shaders the page specializes at build time and builds before the game needs them, in sections: the boot's
    # before the first frame, the rest as the game first draws them (src/rt64_shaders.txt says how it was recorded).
    if (EXISTS ${CMAKE_SOURCE_DIR}/src/rt64_shaders.txt)
        set(RT64_PREBUILT_SHADER_LIST ${CMAKE_SOURCE_DIR}/src/rt64_shaders.txt)
    endif()
else()
    # The desktop build's compiles go through ccache when it is on PATH, so a new build dir or another checkout of the
    # same code compiles only what changed since a build here. CCACHE_BASEDIR, the checkout, makes its paths relative
    # and CCACHE_NOHASHDIR leaves the build dir out of what a compile is hashed by: without both, clang-cl's compiles
    # in one checkout hit nothing of another's. Debug info goes in each object (/Z7), since /Zi's shared PDB can't be
    # cached, so a hit's names the checkout that compiled it first. Precompiled headers (RmlUi's) are off: ccache can't
    # cache a file that includes one.
    find_program(CCACHE_PROGRAM ccache)
    if (CCACHE_PROGRAM AND NOT CMAKE_C_COMPILER_LAUNCHER)
        set(CMAKE_C_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env CCACHE_BASEDIR=${CMAKE_SOURCE_DIR} CCACHE_NOHASHDIR=1
            ${CCACHE_PROGRAM})
        set(CMAKE_CXX_COMPILER_LAUNCHER ${CMAKE_C_COMPILER_LAUNCHER})
        set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
        foreach (flags C_FLAGS_DEBUG CXX_FLAGS_DEBUG C_FLAGS_RELWITHDEBINFO CXX_FLAGS_RELWITHDEBINFO)
            string(REPLACE "/Zi" "/Z7" CMAKE_${flags} "${CMAKE_${flags}}")
        endforeach()
    endif()
    # A Windows release publishes its .pdb beside the zip (tools/release.sh), so it names no folder of the machine that
    # built it, which would name its account: paths in the debug info (and __FILE__) are the checkout's own, as is the
    # build folder, no object keeps its compile line (every include folder), objects the link names by a relative path
    # stay relative, and the exe names its .pdb with no folder.
    if (CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
        add_compile_options("/clang:-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=" /clang:-gno-codeview-command-line)
        add_link_options(/PDBSOURCEPATH:. /PDBALTPATH:%_PDB%)
    endif()
endif()

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(RT64_STATIC TRUE)
set(RT64_SDL_WINDOW_VULKAN TRUE)
add_compile_definitions(HLSL_CPU)

if (WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # SDL 2.30's SDL_endian.h defines _m_prefetch, which clang declares as a builtin in prfchwintrin.h
    add_compile_definitions(__PRFCHWINTRIN_H)
endif()

# lib/rt64, lib/N64ModernRuntime and lib/RecompFrontend are upstream's, at the commits N64Recomp-browser's web forks
# are built on, with its patches/ applied, if tools/build_n64recomp.sh hasn't already. The desktop build takes them too:
# the code the patched N64Recomp writes uses the patched recomp.h (RECOMP_TAIL_CALL), and the web support in them is
# behind __EMSCRIPTEN__.
include(${CMAKE_SOURCE_DIR}/lib/N64Recomp-browser/patches/apply.cmake)
n64recomp_browser_apply_patches(${CMAKE_SOURCE_DIR}/lib)

# The engine draws a frame in several RSP tasks (one a camera, the board's sprites and text in a later one), which RT64
# interpolates as one game frame with RT64_GAME_FRAME_WORKLOADS, on with Emscripten and here on the desktop too: each
# task interpolated as a frame of its own drew frames between the game's from the first tasks alone, without the HUD or
# a text box, which flickered.
set(RT64_GAME_FRAME_WORKLOADS ON)
# The VI thread queues a VI's screen update after it swaps in the framebuffer the game gave it, as with Emscripten:
# queued before, a frame was shown a VI late, after the next frame's first tasks, and RT64_GAME_FRAME_WORKLOADS ended
# most game frames at a wait instead, showing one still drawing in parts (Mario Party 1's next scene inside a star wipe).
set(ULTRAMODERN_SCREEN_UPDATE_AFTER_VI ON)
# A transform that collapses what it draws (a zero determinant) is never paired with one that doesn't between game
# frames, as with Emscripten: an object the game hides by scaling it to 0 or with a matrix of zeros was interpolated
# from its last matrix to none in the frames between (Mario Party 2's star across the whole view, a flat light grey).
set(RT64_SKIP_COLLAPSED_MATCHES ON)
# A framebuffer pair that draws only part of a screen the VI shows is judged by the whole screen, as with Emscripten:
# the game sends some views of a split screen in an RSP task of their own, and their scissor alone, no screen's shape,
# was drawn unnarrowed out to a wide window's edges (three of Fridged Bridges' quarters).
set(RT64_PARTIAL_SCREEN_PAIRS ON)
# The game turns RecompFrontend's single-player mode off, so that four people play four players (src/main/main.cpp),
# and plays as single-player mode until players are assigned, as with Emscripten: without it a player alone needed to
# assign their pad or keyboard first, and the keyboard played every pad's player.
set(RECOMPINPUT_SINGLE_PLAYER_UNTIL_ASSIGNED ON)
# And until then each pad plays a port of its own, in the order they were connected, the keyboard port 1
# (RecompFrontend-web's option): four people with four pads play four players without assigning them.
set(RECOMPINPUT_PADS_IN_ORDER ON)
# A Fast-Forward button to hold, bound on the Controls tab with the game's own (RecompFrontend-web's option; the
# engine's src/fast_forward.cpp runs the game faster while it is held).
set(RECOMPINPUT_FAST_FORWARD ON)
# And Rewind, Save State and Load State (the engine's src/rewind.cpp), which the web's stacks don't allow.
if (NOT EMSCRIPTEN)
    set(RECOMPINPUT_REWIND ON)
endif()
# The engine draws black over a 4:3 scene's sides (its wipe module, at each frame's end) under an extended scissor
# reaching far past the frame's edges, which RT64 took as the frame's width, and on such a frame drew what covers the
# screen's width stretched to the window's: Eatsa Pizza's plate and pizza across a wide window, no black beside them,
# and Crazy Cogs' players and planks over the black. RT64_SCISSOR_INSIDE_FRAMEBUFFER, on with Emscripten and here
# too, counts it only to the frame's edges.
set(RT64_SCISSOR_INSIDE_FRAMEBUFFER ON)
# Hand Line and Sinker's fishing line is the line microcode's G_LINE3D, which RT64 leaves out unless RT64_DRAW_LINES is
# on (issue 104). Off by default, on here and on the page alike.
set(RT64_DRAW_LINES ON)
# The crowd's sprites (Slot Synch's Toads, Goombas, Koopas and Baby Bowsers) edged in their palette's transparent green
# where filtered (issue 104): RT64_FILTER_BY_ALPHA leaves that colour out. Off by default, on here and on the page alike.
set(RT64_FILTER_BY_ALPHA ON)
# A texrect the game moves is paired with its own in the game frame before and drawn between where it stood and where
# it is in the frames between, as with Emscripten (RT64_INTERPOLATE_RECT_SCROLLS): without it the glove that points at
# a file in the file select, one 32-pixel rect, slid to the next file 22 pixels a game frame, 30 steps a second, while
# the stars behind it moved at the display's rate.
set(RT64_INTERPOLATE_RECT_SCROLLS ON)
# A split screen's views and the lines between them move in the frames between the game's own with
# RT64_INTERPOLATE_SCISSORS, as with Emscripten: as a view grew or a line moved, as in Aces High, they stood still for
# the frames between and then jumped (issue 978 of mario-party-trinity-recomp).
set(RT64_INTERPOLATE_SCISSORS ON)
# A texrect that steps a texture is drawn at its quarter-pixel corners, its texture from its top, as the game places
# it, not on the whole pixels they round out to (RT64_SUBPIXEL_TEXRECTS): without it Bobbing Bow-loons' 2D brick wall,
# full-width strips the game re-cuts every game frame as its intro zooms out, stepped unevenly and its bricks shifted
# against the towers (issue 137). Off by default, on here and on the page alike.
set(RT64_SUBPIXEL_TEXRECTS ON)
# A texrect's texture steps a native pixel at a time from the rect's own first texcoords, as the console steps it, not
# on the screen's grid of native pixels, as with Emscripten (RT64_RECT_OWN_PIXEL_GRID): on that grid a rect that
# RT64_INTERPOLATE_RECT_SCROLLS slides between game frames kept its texels where they were until its edge crossed a
# native pixel, so the picture inside it moved a whole line at a time. Parasol Plummet's sky, strips as wide as the
# screen that the game moves up every game frame, moved its clouds a little in the frames between and jumped the rest
# of the way at each game frame (issue 262).
set(RT64_RECT_OWN_PIXEL_GRID ON)
# A scene of the game frame before is paired with one of this frame only where their first projections' matrix groups
# have the same ID, as with Emscripten (RT64_PAIR_SCENES_BY_ID): each piece of a split screen has its camera's own
# (the engine's camera_view.c), and paired by whichever camera differed least, a frame between the game's in Frigid
# Bridges drew Luigi's quarter halfway to another quarter's camera and place, the course from lower down with black
# over its top.
set(RT64_PAIR_SCENES_BY_ID ON)
# What F3DLX2.Rej draws past the near plane is drawn, as on a console and with Emscripten (RT64_REJ_WITHOUT_NEAR_CLIP):
# the engine's gfx_tasks.c joins a frame's 3D tasks into one and sets the near plane's clipping at each joint as the
# next task's microcode has it, the same in every build only when RT64 reads Rej the same in every build.
set(RT64_REJ_WITHOUT_NEAR_CLIP ON)
# A picture is dropped only for a newer one that is drawn already, as Mario Party 2's build has it
# (RT64_DROP_FOR_DRAWN_PRESENTS): without it, while the drawing ran behind the game on a busy PC, every picture was
# dropped for the next one queued, and one stood on the screen as the game went on, for 25 s in Trinity's Tipsy Tourney.
set(RT64_DROP_FOR_DRAWN_PRESENTS ON)
# A draw's render indices and tiles are read once a vertex and handed to its pixels (RT64_FLAT_DRAW_PARAMS), where every
# pixel read them from the buffers itself: the same picture, and in the party setup 29% less of the graphics card's work
# a picture on Direct3D 12 and 5% less on Vulkan (RTX 2070).
set(RT64_FLAT_DRAW_PARAMS ON)
add_subdirectory(${CMAKE_SOURCE_DIR}/lib/rt64 ${CMAKE_BINARY_DIR}/rt64)

set(BUILD_SHARED_LIBS OFF)
add_subdirectory(${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime)

if (EMSCRIPTEN)
    add_subdirectory(${CMAKE_SOURCE_DIR}/lib/N64Recomp-browser/frontend ${CMAKE_BINARY_DIR}/web_frontend)
    # fmt 11.1 (N64Recomp's) leans on <cstdlib> arriving through other headers, which Emscripten's libc++ doesn't do.
    target_compile_options(fmt PRIVATE -include cstdlib)
endif()

target_include_directories(rt64 PRIVATE ${CMAKE_BINARY_DIR}/rt64/src)

# RecompiledFuncs: the game's code, from N64Recomp us.toml, and its audio microcode, from RSPRecomp n_aspMain.us.toml
# (tools/recompile.sh)
add_library(RecompiledFuncs STATIC)

target_compile_options(RecompiledFuncs PRIVATE
    -fno-strict-aliasing
    -Wno-unused-variable
    -Wno-implicit-function-declaration
)
# The microcode's vector unit (librecomp's rsp_vu_impl.hpp) uses SSE4.1 on x86-64, as the program does.
if (CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|AMD64")
    target_compile_options(RecompiledFuncs PRIVATE -march=nehalem)
endif()
# A call to an undeclared function links to a trap in WebAssembly, so it is an error there (N64Recomp-web's funcs.h
# declares every function the recompiled code calls).
if (EMSCRIPTEN)
    target_compile_options(RecompiledFuncs PRIVATE -Werror=implicit-function-declaration)
endif()

target_include_directories(RecompiledFuncs PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/ultramodern/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/librecomp/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/N64Recomp/include
)

# Globbed again at each build: a new recompile can write fewer or more files, which a configured build would miss.
file(GLOB FUNC_C_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/RecompiledFuncs/*.c)
file(GLOB FUNC_CXX_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/RecompiledFuncs/*.cpp)
target_sources(RecompiledFuncs PRIVATE ${FUNC_C_SOURCES} ${FUNC_CXX_SOURCES})

# PatchesLib: the patches (patches/), compiled for MIPS by patches/Makefile and recompiled by N64Recomp patches.toml
# (the runtime's own N64Recomp, target N64RecompCLI). Needs a clang with a MIPS backend and ld.lld
# (PATCHES_C_COMPILER, PATCHES_LD). MP_PATCHES=OFF is for CI only,
# which stops before linking: the game needs the patches to load its overlays and run its processes.
option(MP_PATCHES "Build the patches library (the game needs it)" ON)
set(PATCHES_C_COMPILER clang CACHE STRING "clang with a MIPS backend, for patches/")
set(PATCHES_LD ld.lld CACHE STRING "ld.lld, for patches/")

if (MP_PATCHES)
    add_library(PatchesLib STATIC)

    target_compile_options(PatchesLib PRIVATE
        -fno-strict-aliasing
        -Wno-unused-variable
        -Wno-implicit-function-declaration
    )

    target_include_directories(PatchesLib PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/ultramodern/include
        ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/librecomp/include
        ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/N64Recomp/include
    )

    target_sources(PatchesLib PRIVATE
        ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches.c
        ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches_bin.c
    )

    # make is incremental, so this runs every build and relinks only when a patch source changed.
    add_custom_target(PatchesBin
        COMMAND ${CMAKE_COMMAND} -E env CC=${PATCHES_C_COMPILER} LD=${PATCHES_LD} make
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/patches
        BYPRODUCTS ${CMAKE_SOURCE_DIR}/patches/patches.elf
    )

    # The recompiler runs where the build does: for the page that is tools/recompile.sh's native N64Recomp, not the
    # runtime's target, which Emscripten would build for the browser.
    if (EMSCRIPTEN)
        set(MP_N64RECOMP ${CMAKE_SOURCE_DIR}/build/n64recomp/N64Recomp)
        # The patches call the game's functions: undeclared, a call links to a trap in WebAssembly.
        target_compile_options(PatchesLib PRIVATE -Werror=implicit-function-declaration
            "SHELL:-include ${CMAKE_SOURCE_DIR}/RecompiledFuncs/funcs.h")
    else()
        set(MP_N64RECOMP N64RecompCLI)
    endif()

    add_custom_command(OUTPUT
            ${CMAKE_SOURCE_DIR}/patches/patches.bin
            ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches.c
            ${CMAKE_SOURCE_DIR}/RecompiledPatches/recomp_overlays.inl
            ${CMAKE_SOURCE_DIR}/RecompiledPatches/funcs.h
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_SOURCE_DIR}/RecompiledPatches
        COMMAND ${MP_N64RECOMP} patches.toml
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        DEPENDS ${CMAKE_SOURCE_DIR}/patches/patches.elf ${CMAKE_SOURCE_DIR}/patches.toml
    )

    add_custom_command(OUTPUT ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches_bin.c ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches_bin.h
        COMMAND file_to_c ${CMAKE_SOURCE_DIR}/patches/patches.bin marioparty_patches_bin
            ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches_bin.c ${CMAKE_SOURCE_DIR}/RecompiledPatches/patches_bin.h
        DEPENDS ${CMAKE_SOURCE_DIR}/patches/patches.bin
    )
endif()

add_executable(MarioParty3Recompiled)

target_sources(MarioParty3Recompiled PRIVATE
    ${CMAKE_SOURCE_DIR}/src/main/main.cpp
    ${CMAKE_SOURCE_DIR}/src/main/register_overlays.cpp
    ${CMAKE_SOURCE_DIR}/src/game/config.cpp
    ${CMAKE_SOURCE_DIR}/src/game/libultra.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/process_threads.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/process_rewind.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/rewind.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/hud.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/wipe.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/aspect_ratio.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/board_options.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/character_models.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/window_text.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/input_lag.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/background_colors.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/background_tiles.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/console_grain.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/default_controls.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/fast_forward.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/texture_filter.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/model_ids.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/model_tiles.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/model_textures.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/launcher_background.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/launcher_rom.cpp
    ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/crash_report.cpp
    ${CMAKE_SOURCE_DIR}/src/game/recomp_api.cpp
    ${CMAKE_SOURCE_DIR}/src/game/survey.cpp
    ${CMAKE_SOURCE_DIR}/src/game/camera_list.cpp
    ${CMAKE_SOURCE_DIR}/src/game/rules_book.cpp
    ${CMAKE_SOURCE_DIR}/src/game/character_models.cpp
    ${CMAKE_SOURCE_DIR}/src/game/character_mods.cpp
    ${CMAKE_SOURCE_DIR}/src/game/extra_characters.cpp
    ${CMAKE_SOURCE_DIR}/src/game/select_labels.cpp
    ${CMAKE_SOURCE_DIR}/src/game/models.cpp
    ${CMAKE_SOURCE_DIR}/src/game/pictures.cpp
    ${CMAKE_SOURCE_DIR}/src/game/retarget.cpp
    ${CMAKE_SOURCE_DIR}/src/game/rom_files.cpp
    ${CMAKE_SOURCE_DIR}/src/game/text_fixes.cpp
    ${CMAKE_SOURCE_DIR}/src/game/netplay.cpp
    ${CMAKE_SOURCE_DIR}/src/game/party_extras.cpp
    ${CMAKE_SOURCE_DIR}/src/game/skips.cpp
    ${CMAKE_SOURCE_DIR}/src/game/map_view.cpp
    ${CMAKE_SOURCE_DIR}/src/game/scene_sides.cpp
)
# Online play (lib/mario-party-engine/docs/netplay.md): the engine's netplay, over UDP on the desktop and WebRTC on the
# page (In a browser there).
include(${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/netplay/sources.cmake)
target_sources(MarioParty3Recompiled PRIVATE ${MP_NETPLAY_SOURCES})
target_include_directories(MarioParty3Recompiled PRIVATE ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/netplay)
if (WIN32)
    target_link_libraries(MarioParty3Recompiled PRIVATE ws2_32 winhttp)
elseif (NOT EMSCRIPTEN)
    target_link_libraries(MarioParty3Recompiled PRIVATE ${CMAKE_DL_LIBS})  # libcurl, loaded for the room code mailbox
endif()
if (MP_PATCHES)
    target_sources(MarioParty3Recompiled PRIVATE ${CMAKE_SOURCE_DIR}/src/main/register_patches.cpp)
    # register_patches.cpp includes the patches' section table, which the command above writes in the middle of a
    # build: without this edge an incremental build after a patch moved kept the old table.
    set_source_files_properties(${CMAKE_SOURCE_DIR}/src/main/register_patches.cpp PROPERTIES
        OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/RecompiledPatches/recomp_overlays.inl)
endif()

target_include_directories(MarioParty3Recompiled PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/N64Recomp/include
    ${CMAKE_SOURCE_DIR}/lib/rt64/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty/sse2neon
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/hlslpp/include
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/dxc/inc
    ${CMAKE_SOURCE_DIR}/lib/rt64/src
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/rhi
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/render
    ${CMAKE_SOURCE_DIR}/lib/RecompFrontend/recompinput/include
    ${CMAKE_SOURCE_DIR}/lib/RecompFrontend/recompui/include
    ${CMAKE_SOURCE_DIR}/lib/RecompFrontend/recompui/src
    ${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/nativefiledialog-extended/src/include
    ${CMAKE_CURRENT_BINARY_DIR}
)

# The launcher's thumbnail (icons/512.png, drawn by tools/icon.py from icons/icon.svg): no art from the game.
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/icon_bytes.c ${CMAKE_CURRENT_BINARY_DIR}/icon_bytes.h
    COMMAND file_to_c ${CMAKE_SOURCE_DIR}/icons/512.png icon_bytes ${CMAKE_CURRENT_BINARY_DIR}/icon_bytes.c ${CMAKE_CURRENT_BINARY_DIR}/icon_bytes.h
    DEPENDS ${CMAKE_SOURCE_DIR}/icons/512.png
)

target_sources(MarioParty3Recompiled PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/icon_bytes.c)

# The picture behind the launcher's menu (icons/launcher_background.jpg), made for the project by a player: no art from
# the game. Built in, so the web page needs no file beside it.
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/launcher_background_bytes.c ${CMAKE_CURRENT_BINARY_DIR}/launcher_background_bytes.h
    COMMAND file_to_c ${CMAKE_SOURCE_DIR}/icons/launcher_background.jpg launcher_background_bytes ${CMAKE_CURRENT_BINARY_DIR}/launcher_background_bytes.c ${CMAKE_CURRENT_BINARY_DIR}/launcher_background_bytes.h
    DEPENDS ${CMAKE_SOURCE_DIR}/icons/launcher_background.jpg
)

target_sources(MarioParty3Recompiled PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/launcher_background_bytes.c)

if (CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|AMD64")
    target_compile_options(MarioParty3Recompiled PRIVATE
        -march=nehalem
        -fno-strict-aliasing
        -fms-extensions
    )
else()
    target_compile_options(MarioParty3Recompiled PRIVATE
        -fno-strict-aliasing
        -fms-extensions
    )
endif()

if (MSVC)
    # Disable identical code folding, since this breaks mod function patching as multiple functions can get merged into one.
    target_link_options(MarioParty3Recompiled PRIVATE /OPT:NOICF)
endif()

if (WIN32)
    include(FetchContent)

    if (DEFINED ENV{SDL2_VERSION})
        set(SDL2_VERSION $ENV{SDL2_VERSION})
    else()
        set(SDL2_VERSION "2.30.3")
    endif()

    FetchContent_Declare(
        sdl2
        URL https://github.com/libsdl-org/SDL/releases/download/release-${SDL2_VERSION}/SDL2-devel-${SDL2_VERSION}-VC.zip
    )
    FetchContent_MakeAvailable(sdl2)
    target_include_directories(MarioParty3Recompiled PRIVATE
        ${sdl2_SOURCE_DIR}/include
    )
    target_link_directories(MarioParty3Recompiled PRIVATE
        ${sdl2_SOURCE_DIR}/lib/x64
    )

    add_custom_command(TARGET MarioParty3Recompiled POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${sdl2_SOURCE_DIR}/lib/x64/SDL2.dll"
            "${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/dxc/bin/x64/dxil.dll"
            "${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib/dxc/bin/x64/dxcompiler.dll"
            $<TARGET_FILE_DIR:MarioParty3Recompiled>)

    # A dev build (Debug, RelWithDebInfo) opens a console beside the window for its log; Release, which
    # tools/release.sh builds for players, is a windowed program only.
    set_target_properties(
        MarioParty3Recompiled
        PROPERTIES
            LINK_FLAGS_DEBUG "/SUBSYSTEM:CONSOLE"
            LINK_FLAGS_RELEASE "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup"
            LINK_FLAGS_RELWITHDEBINFO "/SUBSYSTEM:CONSOLE"
            LINK_FLAGS_MINSIZEREL "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup"
    )

    target_sources(MarioParty3Recompiled PRIVATE ${CMAKE_SOURCE_DIR}/icons/app.rc)
    target_link_libraries(MarioParty3Recompiled PRIVATE SDL2 Winmm.lib)
    add_compile_definitions(NOMINMAX)
endif()

if (APPLE)
    find_package(SDL2 REQUIRED)
    target_include_directories(MarioParty3Recompiled PRIVATE ${SDL2_INCLUDE_DIRS})

    set(CMAKE_THREAD_PREFER_PTHREAD TRUE)
    set(THREADS_PREFER_PTHREAD_FLAG TRUE)
    find_package(Threads REQUIRED)

    target_link_libraries(MarioParty3Recompiled PRIVATE ${CMAKE_DL_LIBS} Threads::Threads SDL2::SDL2)
endif()

if (CMAKE_SYSTEM_NAME MATCHES "Linux")
    find_package(SDL2 REQUIRED)
    add_compile_definitions("PLUME_SDL_VULKAN_ENABLED")
    add_compile_definitions("RT64_SDL_WINDOW_VULKAN")
    target_include_directories(MarioParty3Recompiled PRIVATE ${SDL2_INCLUDE_DIRS})

    find_package(Freetype REQUIRED)
    include_directories(${FREETYPE_LIBRARIES})
    target_link_libraries(MarioParty3Recompiled PRIVATE ${FREETYPE_LIBRARIES} SDL2::SDL2)

    set(CMAKE_THREAD_PREFER_PTHREAD TRUE)
    set(THREADS_PREFER_PTHREAD_FLAG TRUE)
    find_package(Threads REQUIRED)

    target_link_libraries(MarioParty3Recompiled PRIVATE "-latomic -static-libstdc++" ${CMAKE_DL_LIBS} Threads::Threads)
    # The window's icon, built in (SDL_SetWindowIcon in src/main/main.cpp).
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/window_icon_bmp.c ${CMAKE_CURRENT_BINARY_DIR}/window_icon_bmp.h
        COMMAND file_to_c ${CMAKE_SOURCE_DIR}/icons/icon.bmp window_icon_bmp
            ${CMAKE_CURRENT_BINARY_DIR}/window_icon_bmp.c ${CMAKE_CURRENT_BINARY_DIR}/window_icon_bmp.h
        DEPENDS ${CMAKE_SOURCE_DIR}/icons/icon.bmp file_to_c
    )
    target_sources(MarioParty3Recompiled PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/window_icon_bmp.c)
endif()

# dxc, for recompui's shaders
set(DXC_COMMON_OPTS "-I${PROJECT_SOURCE_DIR}/src")
set(DXC_DXIL_OPTS "-Wno-ignored-attributes")
set(DXC_SPV_OPTS "-spirv" "-fspv-target-env=vulkan1.0" "-fvk-use-dx-layout")
set(DXC_PS_OPTS "${DXC_COMMON_OPTS}" "-E" "PSMain" "-T ps_6_0" "-D DYNAMIC_RENDER_PARAMS")
set(DXC_VS_OPTS "${DXC_COMMON_OPTS}" "-E" "VSMain" "-T vs_6_0" "-D DYNAMIC_RENDER_PARAMS" "-fvk-invert-y")
set(DXC_CS_OPTS "${DXC_COMMON_OPTS}" "-E" "CSMain" "-T cs_6_0")
set(DXC_GS_OPTS "${DXC_COMMON_OPTS}" "-E" "GSMain" "-T gs_6_0")
set(DXC_RT_OPTS "${DXC_COMMON_OPTS}" "-D" "RT_SHADER" "-T" "lib_6_3" "-fspv-target-env=vulkan1.1spirv1.4" "-fspv-extension=SPV_KHR_ray_tracing" "-fspv-extension=SPV_EXT_descriptor_indexing")

if (CMAKE_HOST_WIN32)
    set(DXC "${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/bin/x64/dxc.exe")
elseif (CMAKE_HOST_APPLE)
    # Apple's binary is universal, so it'll work on both x86_64 and arm64
    set(DXC "DYLD_LIBRARY_PATH=${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/lib/arm64" "${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/bin/arm64/dxc-macos")
elseif (CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|AMD64")
    set(DXC "LD_LIBRARY_PATH=${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/lib/x64" "${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/bin/x64/dxc-linux")
else()
    set(DXC "LD_LIBRARY_PATH=${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/lib/arm64" "${PROJECT_SOURCE_DIR}/lib/rt64/src/contrib/dxc/bin/arm64/dxc-linux")
endif()

set(RECOMP_FRONTEND_N64MODERNRUNTIME_PATH ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime)
set(RECOMP_FRONTEND_RT64_PATH ${CMAKE_SOURCE_DIR}/lib/rt64)
add_subdirectory(${CMAKE_SOURCE_DIR}/lib/RecompFrontend)

# Prints what the process scheduler's threads cost every 5 seconds (lib/mario-party-engine/src/process_threads.cpp).
option(MP_PROCESS_STATS "Print the process scheduler's counts and costs" OFF)
if (MP_PROCESS_STATS)
    # Only its two files, so turning it on rebuilds them and not the game.
    set_source_files_properties(${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/process_threads.cpp
        ${CMAKE_SOURCE_DIR}/src/game/recomp_api.cpp
        PROPERTIES COMPILE_DEFINITIONS MP_PROCESS_STATS)
endif()

if (MP_PATCHES)
    target_link_libraries(MarioParty3Recompiled PRIVATE PatchesLib)
endif()
target_link_libraries(MarioParty3Recompiled PRIVATE
    RecompiledFuncs
    recompui
    recompinput
    librecomp
    ultramodern
    rt64
)

if (EMSCRIPTEN)
    # The page (lib/N64Recomp-browser/frontend), with the menus' fonts and icons and the controller mappings in its .data
    # file. No ROM: the player picks theirs in the launcher, and it stays in the browser.
    n64recomp_browser_frontend_page(MarioParty3Recompiled)
    target_link_options(MarioParty3Recompiled PRIVATE
        "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/assets@/assets"
        "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/recompcontrollerdb.txt@/recompcontrollerdb.txt"
        # The online game check's code for this program: two pages of other builds never share a room.
        -Wl,--build-id)
else()
    target_link_libraries(MarioParty3Recompiled PRIVATE nfd)
endif()

set_property(TARGET MarioParty3Recompiled PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# The engine's rollback proof (its docs/netplay-rollback.md): a test that goes back and runs frames again, switched on by
# MP_ROLLBACK in the environment. Linux on x86-64 only, never in a release.
option(MP_ROLLBACK_PROOF "Build the rollback proof (a test)" OFF)
if (MP_ROLLBACK_PROOF)
    include(${CMAKE_SOURCE_DIR}/lib/mario-party-engine/cmake/rollback_proof.cmake)
    mp_rollback_proof(MarioParty3Recompiled)
endif()

# The engine's netplay sources (lib/mario-party-engine/src/netplay) this game doesn't build yet: compiled, never linked,
# with the game's headers, definitions and options, so that a break in one fails CI here and on the engine's pull
# requests, which run this CI with their own commit (the Online menu and the engine's netplay native include recompui,
# librecomp and ultramodern, which only a game's build has). A source the game lists drops out of this target, and with
# every one listed there is no target. CI compiles its objects beside the game's; no other build asks for them.
if (NOT EMSCRIPTEN)
    file(GLOB MP_ENGINE_NETPLAY_UNBUILT ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/netplay/*.cpp)
    get_target_property(MP_GAME_SOURCES MarioParty3Recompiled SOURCES)
    list(REMOVE_ITEM MP_ENGINE_NETPLAY_UNBUILT ${MP_GAME_SOURCES})
    if (MP_ENGINE_NETPLAY_UNBUILT)
        add_library(EngineNetplayCompileCheck OBJECT EXCLUDE_FROM_ALL ${MP_ENGINE_NETPLAY_UNBUILT})
        target_include_directories(EngineNetplayCompileCheck PRIVATE
            $<TARGET_PROPERTY:MarioParty3Recompiled,INCLUDE_DIRECTORIES>
            ${CMAKE_SOURCE_DIR}/lib/mario-party-engine/src/netplay
        )
        target_compile_options(EngineNetplayCompileCheck PRIVATE $<TARGET_PROPERTY:MarioParty3Recompiled,COMPILE_OPTIONS>)
        target_link_libraries(EngineNetplayCompileCheck PRIVATE recompui recompinput librecomp ultramodern rt64)
    endif()
endif()
