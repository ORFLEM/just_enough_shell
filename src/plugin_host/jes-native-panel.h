#ifndef JES_NATIVE_PANEL_H
#define JES_NATIVE_PANEL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Version 1 isolated panel API. Buffers belong to the worker. They stay valid
 * only during this call. The JSON request is NUL terminated; the returned
 * length is the number of response bytes, not including a terminating NUL.
 * Return 0 or a negative value when unable to produce a response. Do not retain either pointer.
 */
ptrdiff_t jes_isolated_panel_v1(const char *request_json, char *response_json,
                            size_t response_capacity);

#ifdef __cplusplus
}
#endif
#endif
