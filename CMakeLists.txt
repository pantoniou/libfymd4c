cmake_minimum_required(VERSION 3.12)

project(libfymd4c
    VERSION "0.0.1"
    HOMEPAGE_URL "https://github.com/pantoniou/libfymd4c"
    LANGUAGES C
)

option(BUILD_FYMD4C_EXECUTABLE "Whether to compile the fymd4c executable" ON)
option(MD4C_WITH_FYTS "Tree-sitter syntax highlighting of fenced code via libfyts" ON)
set(MD4C_FYPALETTE "auto" CACHE STRING "Palette styling through libfypalette: auto, on or off")
option(ENABLE_ASAN "Enable ASAN support" OFF)


if(WIN32)
    # On Windows, given there is no standard lib install dir etc., we rather
    # by default build static lib.
    option(BUILD_SHARED_LIBS "Build using shared libraries" OFF)
else()
    # On Linux, MD4C is slowly being adding into some distros which prefer
    # shared lib.
    option(BUILD_SHARED_LIBS "Build using shared libraries" ON)
endif()

set(CMAKE_CONFIGURATION_TYPES Debug Release RelWithDebInfo MinSizeRel)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE $ENV{CMAKE_BUILD_TYPE})

    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE "Release")
    endif()
endif()


if(CMAKE_C_COMPILER_ID MATCHES GNU|Clang)
    add_compile_options(-Wall -Wextra -Wsign-compare)
    # A returned address of stack storage is NULL in an optimized build.
    # GCC detects it only when it optimizes.
    include(CheckCCompilerFlag)
    check_c_compiler_flag(-Werror=return-local-addr MD4C_HAVE_WERROR_LOCAL_ADDR)
    if(MD4C_HAVE_WERROR_LOCAL_ADDR)
        add_compile_options(-Werror=return-local-addr)
    endif()
    check_c_compiler_flag(-Werror=return-stack-address MD4C_HAVE_WERROR_STACK_ADDR)
    if(MD4C_HAVE_WERROR_STACK_ADDR)
        add_compile_options(-Werror=return-stack-address)
    endif()

    # Build against the newest C standard the compiler supports, mirroring
    # libfyaml: gnu2x -> c2x -> gnu11.
    include(CheckCCompilerFlag)
    set(_md4c_std "")
    check_c_compiler_flag(-std=gnu2x MD4C_HAS_GNU2X)
    if(MD4C_HAS_GNU2X)
        set(_md4c_std -std=gnu2x)
    else()
        check_c_compiler_flag(-std=c2x MD4C_HAS_C2X)
        if(MD4C_HAS_C2X)
            set(_md4c_std -std=c2x)
        else()
            check_c_compiler_flag(-std=gnu11 MD4C_HAS_GNU11)
            if(MD4C_HAS_GNU11)
                set(_md4c_std -std=gnu11)
            endif()
        endif()
    endif()
    if(_md4c_std)
        add_compile_options(${_md4c_std})
    endif()

    add_compile_definitions(_GNU_SOURCE)
elseif(MSVC)
    # Disable warnings about the so-called unsecured functions:
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    add_compile_options(/W3)

    # Specify proper C runtime library:
    string(REGEX REPLACE "/M[DT]d?" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REGEX REPLACE "/M[DT]d?" "" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
    string(REGEX REPLACE "/M[DT]d?" "" CMAKE_C_FLAGS_RELWITHDEBINFO "{$CMAKE_C_FLAGS_RELWITHDEBINFO}")
    string(REGEX REPLACE "/M[DT]d?" "" CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL}")
    set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} /MTd")
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /MT")
    set(CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELEASE} /MT")
    set(CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_RELEASE} /MT")
endif()

# ASAN support (address + UB + signed-overflow sanitizers), as in libfyaml.
# The flags are applied to libfymd4c (compile + link) and propagated to the
# fymd4c executable through the target's INTERFACE link options.
set(HAVE_ASAN 0)
set(ASAN_C_FLAGS)
if(ENABLE_ASAN)
    set(ASAN_C_FLAGS "-fsanitize=address,signed-integer-overflow,undefined"
                     "-fno-omit-frame-pointer")
    include(CheckCSourceCompiles)
    set(CMAKE_REQUIRED_FLAGS "${ASAN_C_FLAGS}")
    string(REPLACE ";" " " CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS}")
    check_c_source_compiles("int main(void) { return 0; }" ASAN_WORKS)
    unset(CMAKE_REQUIRED_FLAGS)
    if(ASAN_WORKS)
        set(HAVE_ASAN 1)
    else()
        message(FATAL_ERROR "ENABLE_ASAN is on but the sanitizer flags do not work")
    endif()
endif()

include(GNUInstallDirs)

# Shared-library version (soname) for libfymd4c, derived from .libtool-version
# (current:revision:age) exactly as libfyaml does.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/.libtool-version" _LIBTOOL_VERSION)
string(REPLACE ":" ";" _LT_LIST "${_LIBTOOL_VERSION}")
list(GET _LT_LIST 0 LIBTOOL_CURRENT)
list(GET _LT_LIST 1 LIBTOOL_REVISION)
list(GET _LT_LIST 2 LIBTOOL_AGE)
math(EXPR FYMD4C_SOVERSION "${LIBTOOL_CURRENT} - ${LIBTOOL_AGE}")
set(FYMD4C_VERSION_FULL "${FYMD4C_SOVERSION}.${LIBTOOL_AGE}.${LIBTOOL_REVISION}")

if(MD4C_WITH_FYTS)
    # Tree-sitter syntax highlighter (libfyts). We always link its *static*
    # target (`fyts_static` in-tree, `libfyts::fyts_static` when installed) so
    # tree-sitter and the grammars are absorbed (with hidden visibility) into the
    # single libfymd4c shared object, keeping libfyaml its only NEEDED dependency.
    #
    # Provider knob: prefer an installed libfyts, else build it from source.
    #   auto   - use the installed libfyts CMake package if found, else fetch
    #   system - require the installed package (fatal if absent)
    #   fetch  - always build from source via FetchContent
    set(MD4C_FYTS_PROVIDER "auto" CACHE STRING
        "Where to get libfyts: auto, system, or fetch")
    set_property(CACHE MD4C_FYTS_PROVIDER PROPERTY STRINGS auto system fetch)
    if(NOT MD4C_FYTS_PROVIDER MATCHES "^(auto|system|fetch)$")
        message(FATAL_ERROR "MD4C_FYTS_PROVIDER must be one of: auto, system, fetch")
    endif()

    set(_md4c_fyts_from_system 0)
    if(MD4C_FYTS_PROVIDER STREQUAL "system")
        find_package(libfyts CONFIG REQUIRED)
        set(_md4c_fyts_from_system 1)
    elseif(MD4C_FYTS_PROVIDER STREQUAL "auto")
        find_package(libfyts CONFIG QUIET)
        if(libfyts_FOUND)
            set(_md4c_fyts_from_system 1)
        endif()
    endif()

    if(_md4c_fyts_from_system)
        message(STATUS "libfyts: using installed package (${libfyts_DIR})")
        set(MD4C_FYTS_TARGET libfyts::fyts_static)
    else()
        message(STATUS "libfyts: building from source (FetchContent)")
        include(FetchContent)

        # Knob: which language catalogue libfyts fetches and compiles (fetch mode
        # only; a system libfyts ships whatever catalogue it was built with).
        #   minimal - c, cpp, bash, python, diff, json, yaml (smoke set)
        #   default - upstream tree-sitter/* grammars plus diff
        #   full    - the full tree-sitter-language-pack set
        set(MD4C_FYTS_CATALOGUE "minimal" CACHE STRING
            "libfyts language catalogue set: minimal, default, or full")
        set_property(CACHE MD4C_FYTS_CATALOGUE PROPERTY STRINGS minimal default full)
        if(NOT MD4C_FYTS_CATALOGUE MATCHES "^(minimal|default|full)$")
            message(FATAL_ERROR "MD4C_FYTS_CATALOGUE must be one of: minimal, default, full")
        endif()
        # Forward to libfyts (its own cache var; set before MakeAvailable so it wins).
        set(TS_LANGUAGE_CATALOGUE_SET "${MD4C_FYTS_CATALOGUE}" CACHE STRING
            "libfyts language catalogue set" FORCE)

        FetchContent_Declare(libfyts
            GIT_REPOSITORY https://github.com/pantoniou/libfyts.git
            GIT_TAG 489a4c73fd6f154a2fc3b1d98321e77716be72c6
        )
        # Grammars/tree-sitter must be PIC so the static fyts_static links cleanly
        # into our shared libfymd4c.
        set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        FetchContent_MakeAvailable(libfyts)
        # FetchContent keeps libfyts's feature variables in its directory scope.
        get_directory_property(libfyts_HAVE_FYPALETTE
            DIRECTORY "${libfyts_SOURCE_DIR}" DEFINITION FYTS_HAVE_FYPALETTE)
        set(MD4C_FYTS_TARGET fyts_static)
    endif()
endif()

# libfypalette is optional. With it, fymd_renderer_set_palette() styles the
# document through the roles of a palette context. Fenced code takes the
# palette too when the installed libfyts states that it supports one.
set_property(CACHE MD4C_FYPALETTE PROPERTY STRINGS auto on off)
set(MD4C_WITH_FYPALETTE OFF)
set(MD4C_FYTS_PALETTE OFF)
if(NOT MD4C_FYPALETTE STREQUAL "off")
    if(NOT TARGET libfypalette::libfypalette)
        find_package(libfypalette CONFIG QUIET)
    endif()
    if(TARGET libfypalette::libfypalette)
        set(MD4C_WITH_FYPALETTE ON)
    elseif(MD4C_FYPALETTE STREQUAL "on")
        message(FATAL_ERROR "libfypalette not found and MD4C_FYPALETTE is on")
    endif()
endif()
if(MD4C_WITH_FYPALETTE AND MD4C_WITH_FYTS AND libfyts_HAVE_FYPALETTE)
    set(MD4C_FYTS_PALETTE ON)
endif()
message(STATUS "libfymd4c: palette styling ${MD4C_WITH_FYPALETTE}, fenced code ${MD4C_FYTS_PALETTE}")

add_subdirectory(src)
if (BUILD_FYMD4C_EXECUTABLE)
    add_subdirectory(fymd4c)

    # Streaming test: streamed/progressive ANSI output must reconstruct the
    # one-shot render byte-for-byte.
    find_program(PYTHON3_EXECUTABLE NAMES python3 python)
    if (PYTHON3_EXECUTABLE)
        enable_testing()
        add_test(
            NAME stream
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} stream-test.py -p "$<TARGET_FILE:fymd4c-cli>")

        # Golden-output test: block structure (nested lists, blockquote bars).
        add_test(
            NAME render
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} render-test.py -p "$<TARGET_FILE:fymd4c-cli>")

        add_test(
            NAME line-limit
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} line-limit-test.py -p "$<TARGET_FILE:fymd4c-cli>")

        add_executable(line-limit-api-test test/line-limit-api-test.c)
        target_link_libraries(line-limit-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME line-limit-api COMMAND line-limit-api-test)

        add_executable(quote-freeze-api-test test/quote-freeze-api-test.c)
        target_link_libraries(quote-freeze-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME quote-freeze-api COMMAND quote-freeze-api-test)

        add_executable(measure-rows-api-test test/measure-rows-api-test.c)
        target_link_libraries(measure-rows-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME measure-rows-api COMMAND measure-rows-api-test)

        add_executable(heal-api-test test/heal-api-test.c)
        target_link_libraries(heal-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME heal-api COMMAND heal-api-test)

        add_executable(inline-api-test test/inline-api-test.c)
        target_link_libraries(inline-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME inline-api COMMAND inline-api-test)

        add_executable(width-api-test test/width-api-test.c)
        target_link_libraries(width-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME width-api COMMAND width-api-test)

        add_executable(table-api-test test/table-api-test.c)
        target_link_libraries(table-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME table-api COMMAND table-api-test)

        add_executable(sgr-safe-api-test test/sgr-safe-api-test.c)
        target_link_libraries(sgr-safe-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME sgr-safe-api COMMAND sgr-safe-api-test)

        add_test(
            NAME table-size-cli
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} table-size-cli-test.py -p "$<TARGET_FILE:fymd4c-cli>")

        add_executable(fenced-api-test test/fenced-api-test.c)
        target_link_libraries(fenced-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME fenced-api COMMAND fenced-api-test)

        add_executable(row-marks-api-test test/row-marks-api-test.c)
        target_link_libraries(row-marks-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME row-marks-api COMMAND row-marks-api-test)

        add_executable(diff-width-api-test test/diff-width-api-test.c)
        target_link_libraries(diff-width-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME diff-width-api COMMAND diff-width-api-test)

        add_executable(block-renderer-api-test test/block-renderer-api-test.c)
        target_link_libraries(block-renderer-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME block-renderer-api COMMAND block-renderer-api-test)

        add_executable(ui-api-test test/ui-api-test.c)
        target_link_libraries(ui-api-test PRIVATE libfymd4c::libfymd4c)
        add_executable(image-align-api-test test/image-align-api-test.c)
        target_link_libraries(image-align-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME api/image-align COMMAND image-align-api-test)
        add_executable(card-api-test test/card-api-test.c)
        target_link_libraries(card-api-test PRIVATE libfymd4c::libfymd4c)
        add_test(NAME regression/card-background-after-code COMMAND card-api-test)

        if(MD4C_WITH_FYPALETTE)
            target_link_libraries(ui-api-test PRIVATE libfypalette::libfypalette)
            target_compile_definitions(ui-api-test PRIVATE FYMD_TEST_PALETTE)
        endif()
        add_test(NAME ui-api COMMAND ui-api-test)

        # The demo reports a region for each of its clickable labels.
        add_test(NAME ui-demo
            COMMAND "$<TARGET_FILE:fymd-ui>" --color=off --width=60 --height=24
                    --regions)
        set_tests_properties(ui-demo PROPERTIES
            PASS_REGULAR_EXPRESSION "region cmd:quit row=2[0-9]")

        # A slot rendered by a nested renderer: its region is reported and
        # the nested label is placed at the position of the slot.
        add_test(NAME ui-demo-slots
            COMMAND "$<TARGET_FILE:fymd-ui>" --color=off --width=60 --height=24
                    --regions)
        set_tests_properties(ui-demo-slots PROPERTIES
            PASS_REGULAR_EXPRESSION "region preview row=[0-9]+ col=2 width=56 height=1 kind=slot.*region diff:foo.c row=[0-9]+ col=[0-9]+ width=4 height=1 kind=act slot=preview")

        if(MD4C_WITH_FYPALETTE)
            add_executable(palette-api-test test/palette-api-test.c)
            target_link_libraries(palette-api-test PRIVATE
                libfymd4c::libfymd4c libfypalette::libfypalette)
            if(MD4C_FYTS_PALETTE)
                target_compile_definitions(palette-api-test PRIVATE FYMD_TEST_CODE_PALETTE)
            endif()
            add_test(NAME palette-api COMMAND palette-api-test)
            add_test(NAME code-rules
                COMMAND ${PYTHON3_EXECUTABLE}
                        "${CMAKE_CURRENT_SOURCE_DIR}/test/code-rules-test.py"
                        -p "$<TARGET_FILE:fymd4c-cli>")
            add_test(NAME code-bubble
                COMMAND ${PYTHON3_EXECUTABLE}
                        "${CMAKE_CURRENT_SOURCE_DIR}/test/code-bubble-test.py"
                        -p "$<TARGET_FILE:fymd4c-cli>")

            add_test(NAME palette-cli
                COMMAND "$<TARGET_FILE:fymd4c-cli>" --color=on --background=dark
                        --palette=ember "${CMAKE_CURRENT_SOURCE_DIR}/test/palette.md")
            set_tests_properties(palette-cli PROPERTIES
                PASS_REGULAR_EXPRESSION "\\[1;38;2;[0-9]+;[0-9]+;[0-9]+mPlan")

            add_test(NAME palette-cli-bad-theme
                COMMAND "$<TARGET_FILE:fymd4c-cli>" --color=on --palette=no-such-theme
                        "${CMAKE_CURRENT_SOURCE_DIR}/test/palette.md")
            set_tests_properties(palette-cli-bad-theme PROPERTIES WILL_FAIL TRUE)

            # --theme takes a palette theme by its name.
            add_test(NAME palette-cli-theme
                COMMAND "$<TARGET_FILE:fymd4c-cli>" --color=on --background=dark
                        --theme=ember "${CMAKE_CURRENT_SOURCE_DIR}/test/palette.md")
            set_tests_properties(palette-cli-theme PROPERTIES
                PASS_REGULAR_EXPRESSION "\\[1;38;2;[0-9]+;[0-9]+;[0-9]+mPlan")

            add_test(NAME palette-cli-bad-theme-name
                COMMAND "$<TARGET_FILE:fymd4c-cli>" --color=on --theme=no-such-theme
                        "${CMAKE_CURRENT_SOURCE_DIR}/test/palette.md")
            set_tests_properties(palette-cli-bad-theme-name PROPERTIES WILL_FAIL TRUE)
        endif()

        add_test(
            NAME fenced-cli
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} fenced-cli-test.py -p "$<TARGET_FILE:fymd4c-cli>")

        add_test(
            NAME style-examples
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} style-examples-test.py
                    -p "$<TARGET_FILE:fymd4c-cli>"
                    -s "${CMAKE_CURRENT_SOURCE_DIR}/stylings/examples")

        add_test(
            NAME theme-catalogue
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} theme-catalogue-test.py
                    -p "$<TARGET_FILE:fymd4c-cli>"
                    -s "${CMAKE_CURRENT_SOURCE_DIR}/stylings/themes")

        add_test(
            NAME style-image
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/test"
            COMMAND ${PYTHON3_EXECUTABLE} style-image-test.py
                    -p "$<TARGET_FILE:fymd4c-cli>"
                    -s "${CMAKE_CURRENT_SOURCE_DIR}/stylings/themes")

        # CommonMark (+ extension) conformance suites. Each spec file holds a
        # sequence of numbered examples; register every example as its own ctest
        # (driven through `fymd4c -t html`) so `ctest -j` runs them in parallel,
        # mirroring how libfyaml registers each test-suite subtest individually.
        # The example count per file is discovered at configure time from the
        # `<32 backticks> example` markers; run-testsuite.py's `-n N` selects one.
        set(_spec_dir "${CMAKE_CURRENT_SOURCE_DIR}/test")
        file(GLOB _spec_files RELATIVE "${_spec_dir}" "${_spec_dir}/*.txt")
        list(SORT _spec_files)
        foreach(_spec ${_spec_files})
            # Re-run configure if a spec file gains/loses examples.
            set_property(DIRECTORY APPEND PROPERTY
                CMAKE_CONFIGURE_DEPENDS "${_spec_dir}/${_spec}")
            # CMake's regex has no bounded {32} quantifier; `+` matches the run.
            file(STRINGS "${_spec_dir}/${_spec}" _ex_lines REGEX "^`+ example")
            list(LENGTH _ex_lines _ex_count)
            if(_ex_count GREATER 0)
                foreach(_n RANGE 1 ${_ex_count})
                    add_test(
                        NAME "conformance/${_spec}/${_n}"
                        WORKING_DIRECTORY "${_spec_dir}"
                        COMMAND ${PYTHON3_EXECUTABLE} run-testsuite.py
                                -s "${_spec}" -n ${_n}
                                -p "$<TARGET_FILE:fymd4c-cli> -t html")
                    set_tests_properties("conformance/${_spec}/${_n}"
                        PROPERTIES LABELS "conformance")
                endforeach()
            endif()
        endforeach()
    endif ()
endif ()
