#ifndef WEIVEL_COMPATIBILITY_H
#define WEIVEL_COMPATIBILITY_H

#include <stdbool.h>
#include <weivel/core.h>

/** What a host is, for compatibility: the applications it hosts, empty for every one. */
typedef struct weivel_host {
    weivel_strings applications;
} weivel_host;

/**
 * Fills `answer`, a full-size zeroed struct, with the first axis on which `host` or `offers` refuses `manifest`, a
 * manifest the core owns, or with `supported` and its shortfalls when none does. `offers` is NULL, or full-size with
 * readable contracts, its `others` never read. What the answer points at goes into `answer->storage`.
 */
weivel_status weivel_compatibility_decide(const weivel_host *host, const weivel_manifest *manifest,
                                          const weivel_offers *offers, weivel_support *answer);

/** Whether weivel_compatibility_decide would refuse `manifest`. `offers`, full-size, never NULL. */
bool weivel_compatibility_refuses(const weivel_host *host, const weivel_manifest *manifest,
                                  const weivel_offers *offers);

#endif
