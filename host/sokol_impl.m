/* sokol_impl.m - macOS Objective-C translation unit for the sokol implementation.
 *
 * sokol_app.h and sokol_gfx.h state that on macOS/iOS their implementation must
 * be compiled as Objective-C (AppKit windows, Metal views).  The shared body is
 * kept in sokol_impl.c; including it from a .m file makes Apple clang parse the
 * vendored headers as Objective-C without duplicating the SOKOL_IMPL defines.
 *
 * Linux/BSD keep compiling sokol_impl.c directly as C (host/Makefile picks the
 * right one via SOKOL_IMPL_SRC).  Windows uses build.ps1 / MSVC and the .c file.
 */
#include "sokol_impl.c"
