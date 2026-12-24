#include "others.h"
#include "memory.h"

#include <stdlib.h>
#include <string.h>

#include "core_internal.h"
#include "manifest.h"
#include "sized.h"

/** A plugin of the run, and what it could be given but for what the plugins provide. */
typedef struct run_member {
    /** The core's own copy; its `storage` is NULL for the plugin asked for and for a manifest that is malformed. */
    weivel_owned_manifest manifest;
    weivel_contracts contracts;
    bool active;
    /** Refused, now or by its manifest's shape, so it brings nothing. */
    bool out;
} run_member;

typedef struct run_members {
    /** The plugin asked for first, then the others in the caller's order. */
    run_member *items;
    uint32_t count;
    /** Room for everything any member could be given. */
    weivel_contract *offered;
    uint32_t complete;
} run_members;

static weivel_other other_at(const weivel_others *others, uint32_t index) {
    weivel_other other;
    weivel_element_read(others->items, others->count, index, &other, sizeof other);
    return other;
}

bool weivel_others_readable(const weivel_others *others) {
    if (!weivel_elements_readable(others->items, others->count, WEIVEL_OTHER_FIRST_SIZE)) {
        return false;
    }
    for (uint32_t index = 0; index < others->count; index++) {
        weivel_other other = other_at(others, index);
        if (other.manifest == NULL || weivel_sized_size(other.manifest) < WEIVEL_MANIFEST_FIRST_SIZE ||
            !weivel_contracts_readable(&other.contracts)) {
            return false;
        }
    }
    return true;
}

static weivel_status read_member(const weivel_other *other, run_member *member) {
    weivel_manifest_problem problem;
    weivel_status status = weivel_manifest_copy(other->manifest, &member->manifest, &problem);
    member->contracts = other->contracts;
    member->active = other->active != 0;
    if (status == WEIVEL_STATUS_REFUSED) {
        weivel_manifest_problem_free(&problem);
        memset(&member->manifest, 0, sizeof member->manifest);
        member->out = true;
        return WEIVEL_STATUS_OK;
    }
    return status;
}

static void free_members(run_members *members) {
    for (uint32_t index = 0; members->items != NULL && index < members->count; index++) {
        if (members->items[index].manifest.storage != NULL) {
            weivel_manifest_free(&members->items[index].manifest);
        }
    }
    free(members->items);
    free(members->offered);
}

static size_t most_offered(const run_members *members) {
    size_t provided = 0;
    size_t given = 0;
    for (uint32_t index = 0; index < members->count; index++) {
        const run_member *member = &members->items[index];
        provided += member->manifest.value.services.provides.count;
        given = member->contracts.count > given ? member->contracts.count : given;
    }
    return provided + given;
}

static weivel_status read_members(const weivel_manifest *manifest, const weivel_offers *offers, run_members *members) {
    members->count = 1;
    members->offered = NULL;
    members->complete = offers->complete;
    members->items = weivel_memory_allocate_zeroed((size_t)offers->others.count + 1, sizeof *members->items);
    if (members->items == NULL) {
        return WEIVEL_STATUS_OUT_OF_MEMORY;
    }
    members->items[0].manifest.value = *manifest;
    members->items[0].contracts = offers->contracts;
    for (uint32_t index = 0; index < offers->others.count; index++) {
        weivel_other other = other_at(&offers->others, index);
        weivel_status status = read_member(&other, &members->items[members->count]);
        if (status != WEIVEL_STATUS_OK) {
            return status;
        }
        members->count++;
    }
    members->offered = weivel_memory_allocate_zeroed(most_offered(members) + 1, sizeof *members->offered);
    return members->offered == NULL ? WEIVEL_STATUS_OUT_OF_MEMORY : WEIVEL_STATUS_OK;
}

static bool is_offered(const weivel_offers *offered, const char *id) {
    for (uint32_t index = 0; index < offered->contracts.count; index++) {
        if (strcmp(offered->contracts.items[index].id, id) == 0) {
            return true;
        }
    }
    return false;
}

static uint32_t revision_named(const weivel_manifest *manifest, const char *id) {
    for (uint32_t index = 0; index < manifest->contracts.count; index++) {
        if (strcmp(manifest->contracts.items[index].id, id) == 0) {
            return manifest->contracts.items[index].revision;
        }
    }
    return 0;
}

static void add_offer(run_members *members, weivel_offers *offered, const char *id, uint32_t revision) {
    weivel_contract *contract = &members->offered[offered->contracts.count++];
    contract->size = (uint32_t)sizeof *contract;
    contract->id = id;
    contract->revision = revision;
}

static void add_provided(const weivel_core *core, run_members *members, const weivel_manifest *manifest,
                         weivel_offers *offered) {
    for (uint32_t index = 0; index < manifest->services.provides.count; index++) {
        const char *id = manifest->services.provides.items[index].id;
        uint32_t revision = revision_named(manifest, id);
        if (revision != 0 && weivel_registry_may_register(core, manifest->import_name, id) &&
            !is_offered(offered, id)) {
            add_offer(members, offered, id, revision);
        }
    }
}

/** What member `asked` could be given now, in the members' own room, so one answer stands at a time. */
static weivel_offers offers_to(const weivel_core *core, run_members *members, uint32_t asked) {
    const run_member *own = &members->items[asked];
    weivel_offers offered = WEIVEL_INIT(weivel_offers);
    offered.contracts.items = members->offered;
    offered.complete = members->complete;
    for (uint32_t index = 0; index < own->contracts.count; index++) {
        weivel_contract contract;
        weivel_element_read(own->contracts.items, own->contracts.count, index, &contract, sizeof contract);
        add_offer(members, &offered, contract.id, contract.revision);
    }
    for (uint32_t index = 0; index < members->count; index++) {
        if (index != asked && !members->items[index].out) {
            add_provided(core, members, &members->items[index].manifest.value, &offered);
        }
    }
    return offered;
}

/** Judges each other that is still to come and stays so far; answers whether one fell out. */
static bool pass_refuses(const weivel_core *core, run_members *members) {
    bool refused = false;
    for (uint32_t index = 1; index < members->count; index++) {
        run_member *member = &members->items[index];
        if (member->active || member->out) {
            continue;
        }
        weivel_offers offered = offers_to(core, members, index);
        if (weivel_compatibility_refuses(&core->host, &member->manifest.value, &offered)) {
            member->out = true;
            refused = true;
        }
    }
    return refused;
}

weivel_status weivel_others_decide(const weivel_core *core, const weivel_manifest *manifest, const weivel_offers *offers,
                                   weivel_support *answer) {
    run_members members;
    weivel_status status = read_members(manifest, offers, &members);
    if (status == WEIVEL_STATUS_OK) {
        while (pass_refuses(core, &members)) {
        }
        weivel_offers offered = offers_to(core, &members, 0);
        status = weivel_compatibility_decide(&core->host, manifest, &offered, answer);
    }
    free_members(&members);
    return status;
}
