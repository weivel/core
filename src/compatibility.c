#include "compatibility.h"
#include "memory.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "events.h"
#include "manifest.h"
#include "text.h"

static char *with_texts(const char *format, const char *first, const char *second) {
    int length = snprintf(NULL, 0, format, first, second);
    char *text = length < 0 ? NULL : weivel_memory_allocate((size_t)length + 1);
    if (text != NULL) {
        snprintf(text, (size_t)length + 1, format, first, second);
    }
    return text;
}

static char *joined(const weivel_strings *strings) {
    const char *separator = ", ";
    size_t length = 1;
    for (uint32_t index = 0; index < strings->count; index++) {
        length += strlen(strings->items[index]) + (index > 0 ? strlen(separator) : 0);
    }
    char *text = weivel_memory_allocate(length);
    if (text == NULL) {
        return NULL;
    }
    char *cursor = text;
    for (uint32_t index = 0; index < strings->count; index++) {
        if (index > 0) {
            memcpy(cursor, separator, strlen(separator));
            cursor += strlen(separator);
        }
        size_t item_length = strlen(strings->items[index]);
        memcpy(cursor, strings->items[index], item_length);
        cursor += item_length;
    }
    *cursor = '\0';
    return text;
}

static bool hosts_any_target(const weivel_host *host, const weivel_strings *targets) {
    for (uint32_t target = 0; target < targets->count; target++) {
        for (uint32_t application = 0; application < host->applications.count; application++) {
            if (strcmp(targets->items[target], host->applications.items[application]) == 0) {
                return true;
            }
        }
    }
    return false;
}

static bool application_refuses(const weivel_host *host, const weivel_manifest *manifest) {
    return manifest->targets.count > 0 && host->applications.count > 0 &&
           !hosts_any_target(host, &manifest->targets);
}

static weivel_status refuse(weivel_support *answer, const weivel_manifest *manifest, uint32_t axis,
                            const char *detail, const char *fix) {
    weivel_status status = WEIVEL_STATUS_OUT_OF_MEMORY;
    if (detail != NULL && fix != NULL) {
        const char *copies[3];
        answer->storage = weivel_events_copy_refusal(manifest->import_name, detail, fix, copies);
        if (answer->storage != NULL) {
            answer->supported = 0;
            answer->axis = axis;
            answer->refusal.code = WEIVEL_REFUSAL_INCOMPATIBLE;
            answer->refusal.detail = copies[1];
            answer->refusal.fix = copies[2];
            answer->subject = copies[0];
            answer->has_fix = weivel_events_has_fix(fix);
            status = WEIVEL_STATUS_OK;
        }
    }
    return status;
}

static weivel_status refuse_application(const weivel_host *host, const weivel_manifest *manifest,
                                        weivel_support *answer) {
    char *targets = joined(&manifest->targets);
    char *applications = joined(&host->applications);
    char *detail = NULL;
    if (targets != NULL && applications != NULL) {
        detail = with_texts("is built for %s, and this host hosts %s", targets, applications);
    }
    char *fix = with_texts("install it in %s, or add \"%s\" to \"targets\" in its manifest",
                           manifest->targets.items[0], host->applications.items[0]);
    weivel_status status = refuse(answer, manifest, WEIVEL_AXIS_APPLICATION, detail, fix);
    free(targets);
    free(applications);
    free(detail);
    free(fix);
    return status;
}

typedef enum contract_need {
    /** The plugin provides it, so what is offered is none of its business. */
    NEED_NOTHING,
    NEED_WISHED,
    NEED_SERVICE,
    /** Neither provided nor consumed, as how a language loads its plugins: without it the plugin cannot run. */
    NEED_ALWAYS
} contract_need;

static bool names(const weivel_strings *strings, const char *id) {
    for (uint32_t index = 0; index < strings->count; index++) {
        if (strcmp(strings->items[index], id) == 0) {
            return true;
        }
    }
    return false;
}

static bool provides(const weivel_manifest *manifest, const char *id) {
    for (uint32_t index = 0; index < manifest->services.provides.count; index++) {
        if (strcmp(manifest->services.provides.items[index].id, id) == 0) {
            return true;
        }
    }
    return names(&manifest->capabilities.provides, id);
}

static contract_need need_of(const weivel_manifest *manifest, const char *id) {
    if (provides(manifest, id)) {
        return NEED_NOTHING;
    }
    for (uint32_t index = 0; index < manifest->services.consumes.count; index++) {
        const weivel_service_want *want = &manifest->services.consumes.items[index];
        if (strcmp(want->id, id) == 0) {
            return want->optional == WEIVEL_CHOICE_NO ? NEED_SERVICE : NEED_WISHED;
        }
    }
    return names(&manifest->capabilities.consumes, id) ? NEED_WISHED : NEED_ALWAYS;
}

static weivel_contract offered_at(const weivel_offers *offers, uint32_t index) {
    weivel_contract contract;
    weivel_element_read(offers->contracts.items, offers->contracts.count, index, &contract, sizeof contract);
    return contract;
}

/** The revision `id` is offered at, or 0. */
static uint32_t offered_revision(const weivel_offers *offers, const char *id) {
    for (uint32_t index = 0; index < offers->contracts.count; index++) {
        weivel_contract contract = offered_at(offers, index);
        if (strcmp(contract.id, id) == 0) {
            return contract.revision;
        }
    }
    return 0;
}

/** The digits of a contract's number, `2` of `x.2`, or NULL for the first contract of a name, which carries none. */
static const char *number_of(const char *id) {
    const char *number = id + strlen(id);
    while (number > id && number[-1] >= '0' && number[-1] <= '9') {
        number--;
    }
    if (*number == '\0' || *number == '0' || strcmp(number, "1") == 0 || number - id < 2 || number[-1] != '.') {
        return NULL;
    }
    return number;
}

/** Whether `candidate` is a later contract of the name `id` has, compared by digits so no number is too long. */
static bool is_later_contract(const char *candidate, const char *id) {
    const char *candidate_number = number_of(candidate);
    const char *number = number_of(id);
    size_t name_length = number == NULL ? strlen(id) : (size_t)(number - id) - 1;
    if (candidate_number == NULL || (size_t)(candidate_number - candidate) - 1 != name_length ||
        strncmp(candidate, id, name_length) != 0) {
        return false;
    }
    if (number == NULL || strlen(candidate_number) != strlen(number)) {
        return number == NULL || strlen(candidate_number) > strlen(number);
    }
    return strcmp(candidate_number, number) > 0;
}

/** The id of a later contract offered under the name of `id`, the caller's own text, or NULL. */
static const char *later_offered(const weivel_offers *offers, const char *id) {
    for (uint32_t index = 0; index < offers->contracts.count; index++) {
        weivel_contract contract = offered_at(offers, index);
        if (is_later_contract(contract.id, id)) {
            return contract.id;
        }
    }
    return NULL;
}

/** Refuses on the contract axis with two texts built by weivel_text_format, each NULL when memory ran out; frees both. */
static weivel_status refuse_contract(weivel_support *answer, const weivel_manifest *manifest, char *detail, char *fix) {
    weivel_status status = refuse(answer, manifest, WEIVEL_AXIS_CONTRACT, detail, fix);
    free(detail);
    free(fix);
    return status;
}

static weivel_status refuse_older(weivel_support *answer, const weivel_manifest *manifest,
                                  const weivel_contract *needed, uint32_t offered) {
    return refuse_contract(
        answer, manifest,
        weivel_text_format("needs revision %u of \"%s\", and revision %u is offered", (unsigned)needed->revision,
                           needed->id, (unsigned)offered),
        weivel_text_format("update what offers \"%s\" to revision %u or later", needed->id,
                           (unsigned)needed->revision));
}

static weivel_status refuse_absent(weivel_support *answer, const weivel_manifest *manifest, const char *id,
                                   const char *later) {
    if (later != NULL) {
        return refuse_contract(
            answer, manifest, weivel_text_format("was built for \"%s\", and only \"%s\" is offered", id, later),
            weivel_text_format("install a version of it that was built for \"%s\"", later));
    }
    return refuse_contract(answer, manifest, weivel_text_format("needs \"%s\", which is not offered", id),
                           weivel_text_format("install it where \"%s\" is offered", id));
}

/** Whether `needed`, not met by the revision `offered`, refuses the plugin rather than being left out or to the plan. */
static bool refuses(const weivel_offers *offers, contract_need need, uint32_t offered) {
    return need == NEED_ALWAYS || (need == NEED_SERVICE && (offered != 0 || offers->complete != 0));
}

typedef struct shortfall_writer {
    /** NULL while the answer's size is measured. */
    weivel_shortfall *items;
    char *texts;
    uint32_t count;
    size_t text_bytes;
} shortfall_writer;

static void write_shortfall(shortfall_writer *writer, const weivel_contract *wished, uint32_t offered) {
    size_t length = strlen(wished->id) + 1;
    if (writer->items != NULL) {
        weivel_shortfall *item = &writer->items[writer->count];
        item->size = (uint32_t)sizeof *item;
        item->id = memcpy(writer->texts + writer->text_bytes, wished->id, length);
        item->built_with = wished->revision;
        item->offered = offered;
    }
    writer->count++;
    writer->text_bytes += length;
}

static void write_shortfalls(shortfall_writer *writer, const weivel_manifest *manifest, const weivel_offers *offers) {
    for (uint32_t index = 0; index < manifest->contracts.count; index++) {
        const weivel_contract *contract = &manifest->contracts.items[index];
        uint32_t offered = offered_revision(offers, contract->id);
        if (offered < contract->revision && need_of(manifest, contract->id) == NEED_WISHED) {
            write_shortfall(writer, contract, offered);
        }
    }
}

static weivel_status answer_shortfalls(weivel_support *answer, const weivel_manifest *manifest,
                                       const weivel_offers *offers) {
    shortfall_writer measured = {NULL, NULL, 0, 0};
    write_shortfalls(&measured, manifest, offers);
    if (measured.count == 0) {
        return WEIVEL_STATUS_OK;
    }
    size_t item_bytes = (size_t)measured.count * sizeof(weivel_shortfall);
    weivel_shortfall *items = weivel_memory_allocate(item_bytes + measured.text_bytes);
    if (items == NULL) {
        return WEIVEL_STATUS_OUT_OF_MEMORY;
    }
    shortfall_writer writer = {items, (char *)items + item_bytes, 0, 0};
    write_shortfalls(&writer, manifest, offers);
    answer->storage = items;
    answer->shortfalls = items;
    answer->shortfall_count = writer.count;
    return WEIVEL_STATUS_OK;
}

static bool names_contract(const weivel_manifest *manifest, const char *id) {
    for (uint32_t index = 0; index < manifest->contracts.count; index++) {
        if (strcmp(manifest->contracts.items[index].id, id) == 0) {
            return true;
        }
    }
    return false;
}

/** The first service the manifest needs, names no contract for and finds nowhere in complete offers, or NULL. */
static const char *unnamed_need(const weivel_manifest *manifest, const weivel_offers *offers) {
    for (uint32_t index = 0; offers->complete != 0 && index < manifest->services.consumes.count; index++) {
        const char *id = manifest->services.consumes.items[index].id;
        if (need_of(manifest, id) == NEED_SERVICE && !names_contract(manifest, id) &&
            offered_revision(offers, id) == 0) {
            return id;
        }
    }
    return NULL;
}

/** The first contract the manifest names that refuses it, at what it is offered, or NULL. */
static const weivel_contract *refusing_contract(const weivel_manifest *manifest, const weivel_offers *offers,
                                                uint32_t *offered) {
    for (uint32_t index = 0; index < manifest->contracts.count; index++) {
        const weivel_contract *contract = &manifest->contracts.items[index];
        *offered = offered_revision(offers, contract->id);
        if (*offered < contract->revision && refuses(offers, need_of(manifest, contract->id), *offered)) {
            return contract;
        }
    }
    return NULL;
}

bool weivel_compatibility_refuses(const weivel_host *host, const weivel_manifest *manifest,
                                  const weivel_offers *offers) {
    uint32_t offered;
    return application_refuses(host, manifest) || manifest->contracts.count == 0 ||
           refusing_contract(manifest, offers, &offered) != NULL || unnamed_need(manifest, offers) != NULL;
}

/** Fills the answer with the first contract that refuses the manifest; `*refused` false leaves it as it was. */
static weivel_status compare_contracts(const weivel_manifest *manifest, const weivel_offers *offers,
                                       weivel_support *answer, bool *refused) {
    *refused = true;
    if (manifest->contracts.count == 0) {
        return refuse_contract(answer, manifest,
                               weivel_text_format("names no contracts, so nothing says what it was built for"),
                               weivel_text_format("list the contracts it was built with in its manifest"));
    }
    uint32_t offered = 0;
    const weivel_contract *contract = refusing_contract(manifest, offers, &offered);
    if (contract != NULL && offered != 0) {
        return refuse_older(answer, manifest, contract, offered);
    }
    const char *absent = contract != NULL ? contract->id : unnamed_need(manifest, offers);
    if (absent != NULL) {
        return refuse_absent(answer, manifest, absent, later_offered(offers, absent));
    }
    *refused = false;
    return WEIVEL_STATUS_OK;
}

weivel_status weivel_compatibility_decide(const weivel_host *host, const weivel_manifest *manifest,
                                          const weivel_offers *offers, weivel_support *answer) {
    if (application_refuses(host, manifest)) {
        return refuse_application(host, manifest, answer);
    }
    if (offers != NULL) {
        bool refused = false;
        weivel_status status = compare_contracts(manifest, offers, answer, &refused);
        if (status != WEIVEL_STATUS_OK || refused) {
            return status;
        }
        status = answer_shortfalls(answer, manifest, offers);
        if (status != WEIVEL_STATUS_OK) {
            return status;
        }
    }
    answer->supported = 1;
    answer->axis = WEIVEL_AXIS_NONE;
    return WEIVEL_STATUS_OK;
}
