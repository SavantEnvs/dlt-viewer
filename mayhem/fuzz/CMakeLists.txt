# Fuzz build of libqdlt (dlt-viewer's parsing library) + the libFuzzer harnesses in mayhem/harnesses.
# libqdlt's sources are compiled into a STATIC library here so the sanitizer flags reach them
# (upstream builds qdlt as a shared lib); the defines mirror qdlt/CMakeLists.txt + the top level.
cmake_minimum_required(VERSION 3.15)
project(dlt_viewer_fuzz C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network SerialPort)

get_filename_component(DLT_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
file(GLOB QDLT_SOURCES "${DLT_SRC}/qdlt/*.c" "${DLT_SRC}/qdlt/*.cpp" "${DLT_SRC}/qdlt/*.h" "${DLT_SRC}/qdlt/*.hpp")

add_library(qdlt_fuzz STATIC ${QDLT_SOURCES})
target_compile_definitions(qdlt_fuzz PUBLIC
    QT5 QT5_QT6_COMPAT BYTE_ORDER=LITTLE_ENDIAN _TTY_POSIX_ QT_VIEWER
    PLUGIN_INSTALLATION_PATH="plugins")
target_include_directories(qdlt_fuzz PUBLIC "${DLT_SRC}/qdlt" "${DLT_SRC}/src")
target_link_libraries(qdlt_fuzz PUBLIC Qt6::Core Qt6::Network Qt6::SerialPort)

set(LSAN_OFF_SRC "${DLT_SRC}/mayhem/lsan_off.cc" CACHE FILEPATH "TU defining __lsan_is_turned_off")
add_library(lsan_off OBJECT "${LSAN_OFF_SRC}")
add_library(standalone_main OBJECT "$ENV{STANDALONE_FUZZ_MAIN}")
set_source_files_properties("$ENV{STANDALONE_FUZZ_MAIN}" PROPERTIES LANGUAGE C)

set(LIB_FUZZING_ENGINE "$ENV{LIB_FUZZING_ENGINE}")
separate_arguments(LIB_FUZZING_ENGINE)

function(dlt_fuzzer name src)
    add_executable(${name} "${DLT_SRC}/mayhem/harnesses/${src}" $<TARGET_OBJECTS:lsan_off>)
    target_link_libraries(${name} PRIVATE qdlt_fuzz)
    target_link_options(${name} PRIVATE ${LIB_FUZZING_ENGINE})
    add_executable(${name}-standalone "${DLT_SRC}/mayhem/harnesses/${src}"
                   $<TARGET_OBJECTS:lsan_off> $<TARGET_OBJECTS:standalone_main>)
    target_link_libraries(${name}-standalone PRIVATE qdlt_fuzz)
    if(ARGN)
        target_compile_definitions(${name} PRIVATE ${ARGN})
        target_compile_definitions(${name}-standalone PRIVATE ${ARGN})
    endif()
endfunction()

dlt_fuzzer(fuzz_msg fuzz_msg.cpp)
dlt_fuzzer(fuzz_file fuzz_file.cpp)
dlt_fuzzer(fuzz_connection fuzz_connection.cpp)
dlt_fuzzer(fuzz_pcap fuzz_importer.cpp)
dlt_fuzzer(fuzz_mf4 fuzz_importer.cpp FUZZ_MF4)
dlt_fuzzer(fuzz_ctrlmsg fuzz_ctrlmsg.cpp)
dlt_fuzzer(fuzz_filter fuzz_filter.cpp)

# Decoder plugins (plugin/*), compiled into their harness instead of dlopen()ed: the plugin
# sources get the same sanitizer/coverage flags as libqdlt. They link Qt Widgets like upstream's
# add_plugin(); the decode paths fuzzed here never create a widget.
find_package(Qt6 REQUIRED COMPONENTS Widgets PrintSupport)
set(CMAKE_AUTOUIC ON)
function(dlt_plugin_fuzzer name src plugindir)
    file(GLOB PLUGIN_SOURCES "${DLT_SRC}/plugin/${plugindir}/*.cpp" "${DLT_SRC}/plugin/${plugindir}/*.h")
    add_library(${name}_plugin STATIC ${PLUGIN_SOURCES})
    target_include_directories(${name}_plugin PUBLIC "${DLT_SRC}/plugin/${plugindir}")
    target_link_libraries(${name}_plugin PUBLIC qdlt_fuzz Qt6::Widgets Qt6::PrintSupport)
    add_executable(${name} "${DLT_SRC}/mayhem/harnesses/${src}" $<TARGET_OBJECTS:lsan_off>)
    target_link_libraries(${name} PRIVATE ${name}_plugin)
    target_link_options(${name} PRIVATE ${LIB_FUZZING_ENGINE})
    add_executable(${name}-standalone "${DLT_SRC}/mayhem/harnesses/${src}"
                   $<TARGET_OBJECTS:lsan_off> $<TARGET_OBJECTS:standalone_main>)
    target_link_libraries(${name}-standalone PRIVATE ${name}_plugin)
endfunction()

dlt_plugin_fuzzer(fuzz_dbus fuzz_dbus.cpp dltdbusplugin)
dlt_plugin_fuzzer(fuzz_nonverbose fuzz_nonverbose.cpp nonverboseplugin)
dlt_plugin_fuzzer(fuzz_filetransfer fuzz_filetransfer.cpp filetransferplugin)
