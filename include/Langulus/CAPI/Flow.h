/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LANGULUS_CAPI_FLOW_H
#define LANGULUS_CAPI_FLOW_H

#include <Langulus/CAPI/Annies.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Parse a byte span of Flow code using the native parser's optimize option.
   With optimize enabled, the parser may evaluate verbs to fold expressions.
   On success, replaces the caller-owned container's contents and type.
   On error, returns false and leaves the container unchanged. */
LANGULUS_CAPI bool LangulusFlowParse(const char* code, size_t size, bool optimize, LangulusMany* output);

/* Execute a trusted, parsed script immediately. Context may be NULL; script, context
   and output must be distinct. On success, replaces the caller-owned output
   with native execution results (which may be empty). On failure, output is
   unchanged, but executed verbs and their side effects are not rolled back.
   Native execution state is retained: completed verbs may not run again. */
LANGULUS_CAPI bool LangulusFlowExecute(
   LangulusMany* script, const LangulusMany* context, LangulusMany* output);

#ifdef __cplusplus
}
#endif

#endif
