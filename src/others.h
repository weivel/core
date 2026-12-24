#ifndef WEIVEL_OTHERS_H
#define WEIVEL_OTHERS_H

#include <stdbool.h>
#include <weivel/core.h>

/** Whether a caller's other plugins can be read: each with a manifest above its first shape and readable contracts. */
bool weivel_others_readable(const weivel_others *others);

/**
 * Decides as weivel_compatibility_decide does for `manifest`, one the core owns, against the contracts of `offers` and
 * what those of its others provide that are not refused themselves.
 */
weivel_status weivel_others_decide(const weivel_core *core, const weivel_manifest *manifest, const weivel_offers *offers,
                                   weivel_support *answer);

#endif
