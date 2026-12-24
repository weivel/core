#include <stddef.h>
#include <stdlib.h>
#include <weivel/core.h>

#include "check.h"

static weivel_strings strings_of(const char *const *items, uint32_t count) {
    weivel_strings strings = {items, count};
    return strings;
}

static weivel_core *host_of(const char *const *applications, uint32_t count) {
    weivel_core_options options = WEIVEL_INIT(weivel_core_options);
    options.applications = strings_of(applications, count);
    weivel_core *core = NULL;
    CHECK(weivel_core_create(&options, &core, NULL) == WEIVEL_STATUS_OK);
    return core;
}

static weivel_manifest manifest_of(const char *import_name, const char *const *targets, uint32_t count) {
    weivel_manifest manifest = WEIVEL_INIT(weivel_manifest);
    manifest.import_name = import_name;
    manifest.targets = strings_of(targets, count);
    return manifest;
}

static weivel_support supports(weivel_core *core, const weivel_manifest *manifest) {
    weivel_support answer = WEIVEL_INIT(weivel_support);
    CHECK(weivel_supports(core, manifest, NULL, &answer, NULL) == WEIVEL_STATUS_OK);
    return answer;
}

static void check_supported(weivel_core *core, const weivel_manifest *manifest) {
    weivel_support answer = supports(core, manifest);
    CHECK(answer.supported == 1);
    CHECK(answer.axis == WEIVEL_AXIS_NONE);
    CHECK(answer.refusal.code == WEIVEL_REFUSAL_NONE);
    CHECK(answer.refusal.detail == NULL);
    CHECK(answer.refusal.fix == NULL);
    CHECK(weivel_support_release(&answer) == WEIVEL_STATUS_OK);
}

static void check_refused(weivel_core *core, const weivel_manifest *manifest, uint32_t axis, const char *detail,
                          const char *fix) {
    weivel_support answer = supports(core, manifest);
    CHECK(answer.supported == 0);
    CHECK(answer.axis == axis);
    CHECK(answer.refusal.code == WEIVEL_REFUSAL_INCOMPATIBLE);
    check_text(answer.refusal.detail, detail, "detail");
    check_text(answer.refusal.fix, fix, "fix");
    CHECK(weivel_support_release(&answer) == WEIVEL_STATUS_OK);
    CHECK(answer.storage == NULL);
    CHECK(answer.refusal.detail == NULL);
}

static const char *const notes[] = {"notes"};
static const char *const studio[] = {"studio"};

static void another_application_is_refused_on_the_application_axis(void) {
    weivel_core *core = host_of(notes, 1);
    weivel_manifest manifest = manifest_of("studio-thing", studio, 1);
    check_refused(core, &manifest, WEIVEL_AXIS_APPLICATION, "is built for studio, and this host hosts notes",
                  "install it in studio, or add \"notes\" to \"targets\" in its manifest");
    weivel_core_destroy(core);
}

static void either_side_naming_no_application_means_any(void) {
    weivel_core *anywhere = host_of(NULL, 0);
    weivel_manifest targeted = manifest_of("studio-thing", studio, 1);
    check_supported(anywhere, &targeted);
    weivel_core_destroy(anywhere);

    weivel_core *core = host_of(notes, 1);
    weivel_manifest untargeted = manifest_of("anywhere-thing", NULL, 0);
    check_supported(core, &untargeted);
    weivel_core_destroy(core);
}

static void overlapping_application_sets_are_supported(void) {
    const char *const both[] = {"notes", "studio"};
    weivel_core *core = host_of(both, 2);
    weivel_manifest manifest = manifest_of("studio-thing", studio, 1);
    check_supported(core, &manifest);
    weivel_core_destroy(core);
}

static void every_target_and_application_is_named(void) {
    const char *const hosted[] = {"notes", "editor"};
    const char *const targets[] = {"studio", "canvas"};
    weivel_core *core = host_of(hosted, 2);
    weivel_manifest manifest = manifest_of("studio-thing", targets, 2);
    check_refused(core, &manifest, WEIVEL_AXIS_APPLICATION,
                  "is built for studio, canvas, and this host hosts notes, editor",
                  "install it in studio, or add \"notes\" to \"targets\" in its manifest");
    weivel_core_destroy(core);
}

static char *copied(const char *text) {
    size_t length = strlen(text) + 1;
    char *copy = malloc(length);
    memcpy(copy, text, length);
    return copy;
}

static void the_hosts_applications_are_copied_at_create(void) {
    char *application = copied("notes");
    const char **applications = malloc(sizeof *applications);
    applications[0] = application;
    weivel_core *core = host_of(applications, 1);
    memset(application, 'x', strlen(application));
    applications[0] = "studio";
    free(application);
    free((void *)applications);

    weivel_manifest manifest = manifest_of("studio-thing", studio, 1);
    check_refused(core, &manifest, WEIVEL_AXIS_APPLICATION, "is built for studio, and this host hosts notes",
                  "install it in studio, or add \"notes\" to \"targets\" in its manifest");
    weivel_core_destroy(core);
}

static void options_that_end_before_the_applications_describe_a_host_of_everything(void) {
    weivel_core_options options = WEIVEL_INIT(weivel_core_options);
    options.applications = strings_of(notes, 1);
    options.size = (uint32_t)offsetof(weivel_core_options, applications);
    weivel_core *core = NULL;
    CHECK(weivel_core_create(&options, &core, NULL) == WEIVEL_STATUS_OK);

    weivel_manifest manifest = manifest_of("studio-thing", studio, 1);
    check_supported(core, &manifest);
    weivel_core_destroy(core);
}

static void a_host_with_a_null_application_is_malformed(void) {
    const char *const holes[] = {"notes", NULL};
    weivel_core_options options = WEIVEL_INIT(weivel_core_options);
    options.applications = strings_of(holes, 2);
    weivel_core *core = NULL;
    CHECK(weivel_core_create(&options, &core, NULL) == WEIVEL_STATUS_MALFORMED);
    CHECK(core == NULL);
    options.applications = strings_of(NULL, 1);
    CHECK(weivel_core_create(&options, &core, NULL) == WEIVEL_STATUS_MALFORMED);
    CHECK(core == NULL);
}

static void a_malformed_manifest_is_answered_as_data(void) {
    weivel_core *core = host_of(notes, 1);
    weivel_manifest manifest = manifest_of("", notes, 1);
    weivel_support answer = supports(core, &manifest);
    CHECK(answer.supported == 0);
    CHECK(answer.axis == WEIVEL_AXIS_NONE);
    CHECK(answer.refusal.code == WEIVEL_REFUSAL_MALFORMED_MANIFEST);
    check_text(answer.refusal.detail, "the manifest has no import name", "detail");
    check_text(answer.refusal.fix, "give the manifest an import name", "fix");
    weivel_support_release(&answer);
    weivel_core_destroy(core);
}

static void malformed_supports_calls_are_answered_not_crashed(void) {
    weivel_core *core = host_of(notes, 1);
    weivel_manifest manifest = manifest_of("notes-thing", notes, 1);
    weivel_support answer = WEIVEL_INIT(weivel_support);
    uint32_t pending = 0;

    CHECK(weivel_supports(NULL, &manifest, NULL, &answer, NULL) == WEIVEL_STATUS_MALFORMED);
    CHECK(weivel_supports(core, NULL, NULL, &answer, &pending) == WEIVEL_STATUS_MALFORMED);
    CHECK(pending == 1);
    CHECK(weivel_supports(core, &manifest, NULL, NULL, &pending) == WEIVEL_STATUS_MALFORMED);
    CHECK(pending == 2);
    weivel_manifest small = manifest;
    small.size = (uint32_t)offsetof(weivel_manifest, services);
    CHECK(weivel_supports(core, &small, NULL, &answer, &pending) == WEIVEL_STATUS_MALFORMED);
    CHECK(pending == 3);
    weivel_support small_answer = WEIVEL_INIT(weivel_support);
    small_answer.size = (uint32_t)offsetof(weivel_support, storage);
    CHECK(weivel_supports(core, &manifest, NULL, &small_answer, &pending) == WEIVEL_STATUS_MALFORMED);
    CHECK(weivel_support_release(&small_answer) == WEIVEL_STATUS_MALFORMED);
    CHECK(weivel_support_release(NULL) == WEIVEL_STATUS_MALFORMED);

    weivel_manifest elsewhere = manifest_of("studio-thing", studio, 1);
    CHECK(weivel_supports(core, &elsewhere, NULL, &answer, NULL) == WEIVEL_STATUS_OK);
    const char *held = answer.refusal.detail;
    CHECK(weivel_supports(core, &manifest, NULL, &answer, NULL) == WEIVEL_STATUS_MALFORMED);
    CHECK(answer.refusal.detail == held);
    CHECK(weivel_support_release(&answer) == WEIVEL_STATUS_OK);
    weivel_support zeroed;
    memset(&zeroed, 0, sizeof zeroed);
    CHECK(weivel_support_release(&zeroed) == WEIVEL_STATUS_OK);
    weivel_core_destroy(core);
}

/** At most four contracts, each `id` at `revision`, ending at the first without an id. */
typedef struct contract_list {
    weivel_contract items[4];
    uint32_t count;
} contract_list;

typedef struct named_revision {
    const char *id;
    uint32_t revision;
} named_revision;

static contract_list contracts_of(const named_revision *named) {
    contract_list list;
    memset(&list, 0, sizeof list);
    while (list.count < 4 && named[list.count].id != NULL) {
        list.items[list.count] = (weivel_contract)WEIVEL_INIT(weivel_contract);
        list.items[list.count].id = named[list.count].id;
        list.items[list.count].revision = named[list.count].revision;
        list.count++;
    }
    return list;
}

/**
 * One comparison: a plugin that provides the service `reader:pages` and the capability `page.source`, needs the service
 * `store`, wishes for the service `clock` and for the capability `page.style`, built with `built_with`, against
 * `offered`. `detail` NULL means supported, with the shortfalls `short_of`.
 */
typedef struct comparison {
    const char *label;
    named_revision built_with[4];
    named_revision offered[4];
    uint32_t complete;
    const char *detail;
    const char *fix;
    weivel_shortfall short_of[2];
} comparison;

#define SHORT_OF(id, built_with, offered) {(uint32_t)sizeof(weivel_shortfall), id, built_with, offered}

static const comparison comparisons[] = {
    {"what is offered at its revision or later", {{"store", 3}, {"loader", 1}}, {{"store", 3}, {"loader", 9}}, 0, NULL,
     NULL, {{0}}},
    {"a needed service offered older", {{"store", 3}}, {{"store", 2}}, 0,
     "needs revision 3 of \"store\", and revision 2 is offered", "update what offers \"store\" to revision 3 or later",
     {{0}}},
    {"a contract neither provided nor consumed, older", {{"loader", 2}}, {{"loader", 1}}, 0,
     "needs revision 2 of \"loader\", and revision 1 is offered", "update what offers \"loader\" to revision 2 or later",
     {{0}}},
    {"a contract neither provided nor consumed, absent", {{"loader", 1}}, {{"store", 1}}, 0,
     "needs \"loader\", which is not offered", "install it where \"loader\" is offered", {{0}}},
    {"an absent needed service is the plan's", {{"store", 1}}, {{"loader", 1}}, 0, NULL, NULL, {{0}}},
    {"an absent needed service refuses once the offers are complete", {{"store", 1}}, {{"loader", 1}}, 1,
     "needs \"store\", which is not offered", "install it where \"store\" is offered", {{0}}},
    {"a needed service no contract names refuses once the offers are complete", {{"loader", 1}}, {{"loader", 1}}, 1,
     "needs \"store\", which is not offered", "install it where \"store\" is offered", {{0}}},
    {"a later contract of the name leaves the needed service to the plan", {{"store", 1}}, {{"store.2", 1}}, 0, NULL,
     NULL, {{0}}},
    {"a later contract of the name", {{"store", 1}}, {{"store.2", 1}}, 1,
     "was built for \"store\", and only \"store.2\" is offered",
     "install a version of it that was built for \"store.2\"", {{0}}},
    {"a later contract after a numbered one", {{"loader.9", 1}}, {{"loader.10", 1}}, 0,
     "was built for \"loader.9\", and only \"loader.10\" is offered",
     "install a version of it that was built for \"loader.10\"", {{0}}},
    {"an earlier contract of the name is no later one", {{"loader.3", 1}}, {{"loader.2", 1}, {"loader", 7}}, 0,
     "needs \"loader.3\", which is not offered", "install it where \"loader.3\" is offered", {{0}}},
    {"a number of fewer digits is no later one", {{"loader.10", 1}}, {{"loader.9", 1}}, 0,
     "needs \"loader.10\", which is not offered", "install it where \"loader.10\" is offered", {{0}}},
    {"a longer name is no later contract", {{"loader", 1}}, {{"loader.page.2", 1}, {"loader.x2", 1}, {"loader.02", 1}},
     0, "needs \"loader\", which is not offered", "install it where \"loader\" is offered", {{0}}},
    {"what the plugin only wishes for", {{"clock", 4}, {"page.style", 2}}, {{"clock", 3}}, 1,
     "needs \"store\", which is not offered", "install it where \"store\" is offered", {{0}}},
    {"what the plugin only wishes for is a shortfall", {{"clock", 4}, {"page.style", 2}, {"store", 1}},
     {{"clock", 3}, {"store", 1}}, 1, NULL, NULL, {SHORT_OF("clock", 4, 3), SHORT_OF("page.style", 2, 0)}},
    {"what the plugin provides is not compared", {{"reader:pages", 5}, {"page.source", 5}},
     {{"reader:pages", 1}, {"page.source", 1}}, 0, NULL, NULL, {{0}}},
    {"no contract named", {{NULL, 0}}, {{"store", 1}}, 0, "names no contracts, so nothing says what it was built for",
     "list the contracts it was built with in its manifest", {{0}}},
};

static void check_shortfalls(const comparison *compared, const weivel_support *answer) {
    uint32_t expected = compared->short_of[0].id == NULL ? 0 : compared->short_of[1].id == NULL ? 1 : 2;
    CHECK(answer->shortfall_count == expected);
    CHECK((answer->shortfalls == NULL) == (expected == 0));
    for (uint32_t index = 0; index < expected && index < answer->shortfall_count; index++) {
        const weivel_shortfall *shortfall = &answer->shortfalls[index];
        CHECK(shortfall->size == sizeof *shortfall);
        check_text(shortfall->id, compared->short_of[index].id, compared->label);
        CHECK(shortfall->built_with == compared->short_of[index].built_with);
        CHECK(shortfall->offered == compared->short_of[index].offered);
    }
}

static void check_comparison(weivel_core *core, const comparison *compared) {
    static const char *const provides[] = {"page.source"};
    static const char *const consumes[] = {"page.style"};
    weivel_service_offer offer = WEIVEL_INIT(weivel_service_offer);
    offer.id = "reader:pages";
    weivel_service_want wants[2] = {WEIVEL_INIT(weivel_service_want), WEIVEL_INIT(weivel_service_want)};
    wants[0].id = "store";
    wants[0].optional = WEIVEL_CHOICE_NO;
    wants[1].id = "clock";
    contract_list built_with = contracts_of(compared->built_with);
    contract_list offered = contracts_of(compared->offered);
    weivel_manifest manifest = manifest_of("reader", NULL, 0);
    manifest.capabilities.provides = strings_of(provides, 1);
    manifest.capabilities.consumes = strings_of(consumes, 1);
    manifest.services.provides.items = &offer;
    manifest.services.provides.count = 1;
    manifest.services.consumes.items = wants;
    manifest.services.consumes.count = 2;
    manifest.contracts.items = built_with.items;
    manifest.contracts.count = built_with.count;
    weivel_offers offers = WEIVEL_INIT(weivel_offers);
    offers.contracts.items = offered.items;
    offers.contracts.count = offered.count;
    offers.complete = compared->complete;

    weivel_support answer = WEIVEL_INIT(weivel_support);
    printf("%s\n", compared->label);
    CHECK(weivel_supports(core, &manifest, &offers, &answer, NULL) == WEIVEL_STATUS_OK);
    CHECK((answer.supported == 1) == (compared->detail == NULL));
    CHECK((answer.axis == WEIVEL_AXIS_NONE) == (compared->detail == NULL));
    if (compared->detail != NULL && answer.refusal.detail != NULL) {
        CHECK(answer.axis == WEIVEL_AXIS_CONTRACT);
        CHECK(answer.refusal.code == WEIVEL_REFUSAL_INCOMPATIBLE);
        check_text(answer.refusal.detail, compared->detail, compared->label);
        check_text(answer.refusal.fix, compared->fix, compared->label);
        check_text(answer.subject, "reader", compared->label);
    }
    check_shortfalls(compared, &answer);
    CHECK(weivel_support_release(&answer) == WEIVEL_STATUS_OK);
    CHECK(answer.shortfalls == NULL && answer.shortfall_count == 0);
}

static void contracts_are_compared_by_who_needs_them(void) {
    weivel_core *core = host_of(NULL, 0);
    for (size_t index = 0; index < sizeof comparisons / sizeof comparisons[0]; index++) {
        check_comparison(core, &comparisons[index]);
    }
    weivel_core_destroy(core);
}

static void the_application_is_refused_before_the_contracts(void) {
    weivel_core *core = host_of(notes, 1);
    weivel_manifest manifest = manifest_of("studio-thing", studio, 1);
    weivel_offers offers = WEIVEL_INIT(weivel_offers);
    weivel_support answer = WEIVEL_INIT(weivel_support);
    CHECK(weivel_supports(core, &manifest, &offers, &answer, NULL) == WEIVEL_STATUS_OK);
    CHECK(answer.axis == WEIVEL_AXIS_APPLICATION);
    weivel_support_release(&answer);
    weivel_core_destroy(core);
}

static void without_offers_no_contract_is_compared(void) {
    weivel_core *core = host_of(NULL, 0);
    weivel_manifest manifest = manifest_of("anything", NULL, 0);
    check_supported(core, &manifest);
    weivel_core_destroy(core);
}

static void offers_that_cannot_be_read_are_malformed(void) {
    weivel_core *core = host_of(NULL, 0);
    weivel_manifest manifest = manifest_of("reader", NULL, 0);
    const named_revision broken[][4] = {{{"", 1}}, {{"store", 0}}, {{"store", 1}, {"store", 2}}};
    weivel_support answer = WEIVEL_INIT(weivel_support);
    weivel_offers offers = WEIVEL_INIT(weivel_offers);
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        contract_list list = contracts_of(broken[index]);
        offers.contracts.items = list.items;
        offers.contracts.count = list.count;
        CHECK(weivel_supports(core, &manifest, &offers, &answer, NULL) == WEIVEL_STATUS_MALFORMED);
        CHECK(answer.storage == NULL);
    }
    offers.contracts.items = NULL;
    offers.contracts.count = 1;
    CHECK(weivel_supports(core, &manifest, &offers, &answer, NULL) == WEIVEL_STATUS_MALFORMED);
    offers.contracts.count = 0;
    offers.size = (uint32_t)offsetof(weivel_offers, complete);
    CHECK(weivel_supports(core, &manifest, &offers, &answer, NULL) == WEIVEL_STATUS_MALFORMED);
    weivel_core_destroy(core);
}

int main(void) {
    contracts_are_compared_by_who_needs_them();
    the_application_is_refused_before_the_contracts();
    without_offers_no_contract_is_compared();
    offers_that_cannot_be_read_are_malformed();
    another_application_is_refused_on_the_application_axis();
    either_side_naming_no_application_means_any();
    overlapping_application_sets_are_supported();
    every_target_and_application_is_named();
    the_hosts_applications_are_copied_at_create();
    options_that_end_before_the_applications_describe_a_host_of_everything();
    a_host_with_a_null_application_is_malformed();
    a_malformed_manifest_is_answered_as_data();
    malformed_supports_calls_are_answered_not_crashed();
    return check_summary("compatibility_test");
}
