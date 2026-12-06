/*
 * sourcekitdInProc.framework: SourceKit for macOS programs that load it from the developer dir's toolchain, as
 * SwiftLint (through SourceKitten) does from Xcode's. Xcode's own is arm64 only now, and Darling runs x86_64, so this
 * one forwards each function of sourcekitd's C API to the host Swift toolchain's Linux libsourcekitdInProc.so, which
 * exports the same functions, through Darling's ELF loader: x86_64 has one calling convention on both sides, so every
 * export is a jump to the host function and the arguments pass as they are.
 *
 * The host library is $LINUX_SOURCEKIT_LIB_PATH/libsourcekitdInProc.so (the variable SourceKitten reads on Linux),
 * else the host's library search path's libsourcekitdInProc.so. Without one, a call prints why and aborts.
 *
 * The program names files by its own paths (/Volumes/SystemRoot/home/..., Darling's /tmp), which the host library
 * cannot open: a string given to sourcekitd that is the absolute path of a file or dir the program sees (a source
 * file, a compiler argument) goes to the host library as the host's path of that file.
 *
 * Callbacks (blocks, function pointers) run on the calling thread for the synchronous calls (variant appliers,
 * sourcekitd_send_request_sync); ones the host library calls from threads of its own (asynchronous requests,
 * notification handlers) would run macOS code on a Linux thread, which Darling has not set up.
 */
#ifndef __x86_64__
#error sourcekitdInProc forwards to the host library on x86_64 only
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <elfcalls.h>

extern struct elf_calls* _elfcalls;

static void missing(void)
{
	fprintf(stderr, "sourcekitdInProc: the host's libsourcekitdInProc.so did not load "
		"(set LINUX_SOURCEKIT_LIB_PATH to the Swift toolchain's usr/lib)\n");
	abort();
}

#define F(name) \
	__attribute__((visibility("hidden"))) void* host_##name = (void*) missing; \
	__asm__(".text\n.globl _" #name "\n.p2align 4\n_" #name ":\n\tjmpq *_host_" #name "(%rip)\n");
#define S(name) __attribute__((visibility("hidden"))) void* host_##name = (void*) missing;
#include "functions.h"
#undef F
#undef S

extern int __darling_vchroot_expand(const char* path, char* out);

/* The host's path of PATH when it is the absolute path of something that exists, in BUF; else PATH */
static const char* host_path(const char* path, char buf[4096])
{
	if (path == NULL || path[0] != '/' || strnlen(path, 4096) >= 4096 || strchr(path, '\n') != NULL)
		return path;
	if (access(path, F_OK) != 0 || __darling_vchroot_expand(path, buf) != 0)
		return path;
	return buf;
}

typedef void* sourcekitd_object_t;

sourcekitd_object_t sourcekitd_request_string_create(const char* string)
{
	char buf[4096];
	return ((sourcekitd_object_t (*)(const char*)) host_sourcekitd_request_string_create)(host_path(string, buf));
}

void sourcekitd_request_dictionary_set_string(sourcekitd_object_t dict, void* key, const char* string)
{
	char buf[4096];
	((void (*)(sourcekitd_object_t, void*, const char*)) host_sourcekitd_request_dictionary_set_string)(dict, key, host_path(string, buf));
}

void sourcekitd_request_array_set_string(sourcekitd_object_t array, size_t index, const char* string)
{
	char buf[4096];
	((void (*)(sourcekitd_object_t, size_t, const char*)) host_sourcekitd_request_array_set_string)(array, index, host_path(string, buf));
}

__attribute__((constructor)) static void load(void)
{
	if (_elfcalls == NULL)
		return;
	const char* dir = getenv("LINUX_SOURCEKIT_LIB_PATH");
	void* lib = NULL;
	if (dir != NULL && *dir != '\0') {
		char path[4096];
		if (snprintf(path, sizeof(path), "%s/libsourcekitdInProc.so", dir) < (int) sizeof(path))
			lib = _elfcalls->dlopen(path);
	}
	if (lib == NULL)
		lib = _elfcalls->dlopen("libsourcekitdInProc.so");
	if (lib == NULL) {
		const char* e = _elfcalls->dlerror();
		fprintf(stderr, "sourcekitdInProc: %s\n", e ? e : "no libsourcekitdInProc.so");
		return;
	}
#define F(name) { void* p = _elfcalls->dlsym(lib, #name); if (p != NULL) host_##name = p; }
#define S F
#include "functions.h"
#undef F
#undef S
}
