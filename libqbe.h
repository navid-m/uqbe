#ifndef QBE_LIBQBE_H
#define QBE_LIBQBE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Compile one QBE IL file to assembly.  Returns 0 on success. */
int qbe_compile_file(const char *in_path, const char *out_path,
                     const char *target_name);

/* Compile a QBE IL buffer to assembly.  Returns 0 on success. */
int qbe_compile_buffer(const char *src, size_t len, const char *out_path,
                       const char *target_name);

/* Name of the target selected for the host. */
const char *qbe_default_target(void);

/* Nonzero when target_name is one of the targets built into this QBE. */
int qbe_target_supported(const char *target_name);

/* Space separated list of supported target names. */
const char *qbe_target_list(void);

#ifdef __cplusplus
}
#endif

#endif
