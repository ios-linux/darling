project(clt)

set(CLT_ROOT libexec/darling/Library/Developer/DarlingCLT)

install(DIRECTORY DESTINATION ${CLT_ROOT})

add_definitions(-DDEBUG)

add_darling_executable(xcrun_clt xcrun.c)
set_target_properties(xcrun_clt PROPERTIES OUTPUT_NAME xcrun)
install(TARGETS xcrun_clt DESTINATION ${CLT_ROOT}/usr/bin)

# SourceKit where a Mac's toolchain has it (usr/lib of the developer dir): forwards to the host's Linux
# libsourcekitdInProc.so (sourcekitd/sourcekitd.c)
add_framework(sourcekitdInProc
	CURRENT_VERSION
	VERSION "A"
	PARENT_DIR "/Library/Developer/DarlingCLT/usr/lib"
	SOURCES sourcekitd/sourcekitd.c
	DEPENDENCIES system
)
target_include_directories(sourcekitdInProc PRIVATE ${CMAKE_SOURCE_DIR}/src/startup/mldr/elfcalls)
