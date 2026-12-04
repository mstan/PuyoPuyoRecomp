#include "puyo_localization_mods.h"
#include "host_atomic_file.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

static char s_settings[1024] = "puyo-localization.ini";
static char s_error[256];
static int s_requested; /* Preview slice defaults OFF; never a live runtime flag. */

static char *trim(char *text)
{
    size_t n;
    while (*text == ' ' || *text == '\t') ++text;
    n = strlen(text);
    while (n && (text[n - 1] == ' ' || text[n - 1] == '\t' ||
                 text[n - 1] == '\r' || text[n - 1] == '\n'))
        text[--n] = 0;
    return text;
}

void puyo_localization_load_settings(const char *settings_path)
{
    static const char filename[] = "puyo-localization.ini";
    const char *slash, *backslash, *separator;
    size_t prefix;
    FILE *file;
    char line[256];
    int valid_language = 1;

    s_requested = 0;
    s_error[0] = 0;
    s_settings[0] = 0;
    if (!settings_path || !*settings_path) settings_path = "settings.ini";
    slash = strrchr(settings_path, '/');
    backslash = strrchr(settings_path, '\\');
    separator = slash && (!backslash || slash > backslash) ? slash : backslash;
    prefix = separator ? (size_t)(separator - settings_path) + 1u : 0u;
    if (prefix > sizeof s_settings - sizeof filename) {
        snprintf(s_error, sizeof s_error, "The language settings location is too long.");
        return;
    }
    memcpy(s_settings, settings_path, prefix);
    memcpy(s_settings + prefix, filename, sizeof filename);
    file = fopen(s_settings, "rb");
    if (!file) {
        if (errno != ENOENT)
            snprintf(s_error, sizeof s_error, "Could not read the language preference. Original Japanese is selected.");
        return;
    }
    while (fgets(line, sizeof line, file)) {
        char *key = trim(line), *value = strchr(key, '=');
        if (!*key || *key == '#' || *key == ';' || *key == '[' || !value) continue;
        *value++ = 0;
        key = trim(key);
        value = trim(value);
        if (!strcmp(key, "enabled"))
            s_requested = !strcmp(value, "1") || !strcmp(value, "true");
        else if (!strcmp(key, "language") && strcmp(value, "en"))
            valid_language = 0;
    }
    if (ferror(file) || !valid_language) {
        s_requested = 0;
        snprintf(s_error, sizeof s_error, "Could not read the language preference. Original Japanese is selected.");
    }
    fclose(file);
}

int puyo_localization_requested(void)
{
    return s_requested != 0;
}

#if RECOMP_LAUNCHER
#include "recomp_launcher.h"

#define PUYO_PACKAGE "puyo.localization"
#define PUYO_FEATURE "localization"
#define PUYO_VERSION "0.1.0-slice1"
#define PUYO_AUTHORS "Scrambled Beans; RadioTails; Lost in Localization; SnowyAria; Poppin'\xE2\x98\x85Neni"
#define PUYO_SOURCE "https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1"
#define COPY(dst, value) snprintf(dst, sizeof(dst), "%s", (value))
#define BASE(member, ...) (s_base && s_base->member ? s_base->member(s_base->ctx, __VA_ARGS__) : 0)

static const RecompLauncherCModProvider *s_base;

static int ours(const char *package)
{
    return package && !strcmp(package, PUYO_PACKAGE);
}

static int own_feature(const char *package, const char *feature)
{
    return ours(package) && feature && !strcmp(feature, PUYO_FEATURE);
}

static int packages(void *ctx)
{
    (void)ctx;
    return 1 + (s_base && s_base->package_count ? s_base->package_count(s_base->ctx) : 0);
}

static int features(void *ctx)
{
    (void)ctx;
    return 1 + (s_base && s_base->feature_count ? s_base->feature_count(s_base->ctx) : 0);
}

static const char *selection_status(void)
{
    return s_requested ?
        "English preview: four menu labels and Draco's story scene. Applied at next game start." :
        "Off: original Japanese. Changes apply at next game start.";
}

static int package_get(void *ctx, int index, RecompLauncherCModPackage *out)
{
    (void)ctx;
    if (index > 0) return BASE(package_get, index - 1, out);
    if (index < 0 || !out) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->id, PUYO_PACKAGE);
    COPY(out->version, PUYO_VERSION);
    COPY(out->name, "Puyo Puyo Localization");
    COPY(out->author, PUYO_AUTHORS);
    COPY(out->description, "English preview of the four main-menu mode labels and Draco's full story scene. Other Japanese scenes and surfaces are unchanged. Turn Localization off for the original Japanese. Changes apply at the next game start.");
    COPY(out->license, "Fan translation reference; see package notices");
    COPY(out->source_name, "Scrambled Beans Puyo Puyo English V1.1");
    COPY(out->source_url, PUYO_SOURCE);
    COPY(out->status, s_error[0] ? s_error : selection_status());
    COPY(out->author_links[0].name, "Scrambled Beans");
    COPY(out->author_links[0].url, "https://github.com/Scrambled-Beans");
    COPY(out->author_links[1].name, "RadioTails");
    COPY(out->author_links[1].url, "https://x.com/RadioTails");
    COPY(out->author_links[2].name, "Lost in Localization");
    COPY(out->author_links[2].url, "https://lostinlocalization.com/");
    COPY(out->author_links[3].name, "SnowyAria");
    COPY(out->author_links[3].url, "https://x.com/SnowyAria");
    COPY(out->author_links[4].name, "Poppin'\xE2\x98\x85Neni");
    COPY(out->author_links[4].url, "https://www.nenilein.com/about");
    out->author_link_count = 5;
    out->enabled = s_requested;
    out->option_count = 1;
    out->has_error = s_error[0] != 0;
    return 1;
}

static int feature_get(void *ctx, int index, RecompLauncherCModFeature *out)
{
    RecompLauncherCModPackage package;
    if (index > 0) return BASE(feature_get, index - 1, out);
    if (index < 0 || !out || !package_get(ctx, 0, &package)) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->id, PUYO_FEATURE);
    COPY(out->package_id, package.id);
    COPY(out->package_version, package.version);
    COPY(out->package_name, package.name);
    COPY(out->name, "Localization");
    COPY(out->author, package.author);
    memcpy(out->author_links, package.author_links, sizeof out->author_links);
    out->author_link_count = package.author_link_count;
    COPY(out->description, package.description);
    COPY(out->source_name, package.source_name);
    COPY(out->source_url, package.source_url);
    COPY(out->group, "Language");
    COPY(out->status, package.status);
    out->enabled = package.enabled;
    out->has_error = package.has_error;
    out->option_count = 1;
    out->channel = RECOMP_MOD_CHANNEL_EXPERIMENTAL;
    return 1;
}

static int option_get(void *ctx, const char *package, int index, RecompLauncherCModOption *out)
{
    (void)ctx;
    if (!ours(package)) return BASE(option_get, package, index, out);
    if (index != 0 || !out) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->id, "language");
    COPY(out->label, "Language");
    COPY(out->description, "English preview: menu mode labels and Draco's scene. Applies at next game start. Turn Localization off for Japanese.");
    COPY(out->group, "Language");
    COPY(out->value, "en");
    COPY(out->default_value, "en");
    out->type = RECOMP_MOD_OPTION_CHOICE;
    out->choice_count = 1;
    return 1;
}

static int choice_get(void *ctx, const char *package, const char *option, int index,
                      RecompLauncherCModChoice *out)
{
    (void)ctx;
    if (!ours(package)) return BASE(choice_get, package, option, index, out);
    if (!option || strcmp(option, "language") || index != 0 || !out) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->value, "en");
    COPY(out->label, "English");
    return 1;
}

static int feature_option_get(void *ctx, const char *package, const char *feature,
                              int index, RecompLauncherCModOption *out)
{
    if (!ours(package)) return BASE(feature_option_get, package, feature, index, out);
    return own_feature(package, feature) && option_get(ctx, package, index, out);
}

static int feature_choice_get(void *ctx, const char *package, const char *feature,
                              const char *option, int index, RecompLauncherCModChoice *out)
{
    if (!ours(package)) return BASE(feature_choice_get, package, feature, option, index, out);
    return own_feature(package, feature) && choice_get(ctx, package, option, index, out);
}

static int set_enabled(void *ctx, const char *package, int enabled)
{
    (void)ctx;
    if (!ours(package)) return BASE(set_enabled, package, enabled);
    s_requested = enabled != 0;
    s_error[0] = 0;
    return 1;
}

static int feature_enable(void *ctx, const char *package, const char *feature, int enabled)
{
    if (!ours(package)) return BASE(feature_enable, package, feature, enabled);
    return own_feature(package, feature) && set_enabled(ctx, package, enabled);
}

static int set_option(void *ctx, const char *package, const char *option, const char *value)
{
    (void)ctx;
    if (!ours(package)) return BASE(set_option, package, option, value);
    if (!option || strcmp(option, "language") || !value || strcmp(value, "en")) {
        COPY(s_error, "Choose English from the language list, or turn Localization off for Japanese.");
        return 0;
    }
    s_error[0] = 0;
    return 1;
}

static int feature_set_option(void *ctx, const char *package, const char *feature,
                              const char *option, const char *value)
{
    if (!ours(package)) return BASE(feature_set_option, package, feature, option, value);
    return own_feature(package, feature) && set_option(ctx, package, option, value);
}

static int version_count(void *ctx, const char *package)
{
    (void)ctx;
    return ours(package) ? 1 : BASE(version_count, package);
}

static int version_get(void *ctx, const char *package, int index, RecompLauncherCModVersion *out)
{
    (void)ctx;
    if (!ours(package)) return BASE(version_get, package, index, out);
    if (index != 0 || !out) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->version, PUYO_VERSION);
    out->selected = 1;
    return 1;
}

static int select_version(void *ctx, const char *package, const char *version)
{
    (void)ctx;
    if (!ours(package)) return BASE(select_version, package, version);
    return version && !strcmp(version, PUYO_VERSION);
}

static int remove_package(void *ctx, const char *package, const char *version)
{
    (void)ctx;
    if (!ours(package)) return BASE(remove_package, package, version);
    COPY(s_error, "Localization is built in. Turn it off for the original Japanese.");
    return 0;
}

static int diagnostic_count(void *ctx, const char *package, const char *feature)
{
    (void)ctx;
    if (!ours(package)) return BASE(diagnostic_count, package, feature);
    return (!feature || own_feature(package, feature)) && s_error[0] != 0;
}

static int diagnostic_get(void *ctx, const char *package, const char *feature, int index,
                          RecompLauncherCModDiagnostic *out)
{
    (void)ctx;
    if (!ours(package)) return BASE(diagnostic_get, package, feature, index, out);
    if (index != 0 || !out || !diagnostic_count(ctx, package, feature)) return 0;
    memset(out, 0, sizeof *out);
    out->severity = RECOMP_MOD_DIAGNOSTIC_ERROR;
    COPY(out->resource, "Language preference");
    COPY(out->message, s_error);
    COPY(out->related_package_id, PUYO_PACKAGE);
    COPY(out->related_feature_id, PUYO_FEATURE);
    return 1;
}

static int resource_count(void *ctx, const char *package, const char *feature)
{
    (void)ctx;
    return ours(package) ? 0 : BASE(feature_resource_count, package, feature);
}

static int resource_get(void *ctx, const char *package, const char *feature, int index,
                        RecompLauncherCModResource *out)
{
    (void)ctx;
    return !ours(package) && BASE(feature_resource_get, package, feature, index, out);
}

static int resource_set(void *ctx, const char *package, const char *feature,
                        const char *resource, const char *path)
{
    (void)ctx;
    return !ours(package) && BASE(feature_resource_set_path, package, feature, resource, path);
}

static int same_file(const char *bytes, size_t size)
{
    char previous[128];
    size_t count;
    int equal;
    FILE *file = fopen(s_settings, "rb");
    if (!file) return 0;
    count = fread(previous, 1, sizeof previous, file);
    equal = !ferror(file) && count == size && !memcmp(previous, bytes, size);
    fclose(file);
    return equal;
}

static int commit(void *ctx, const char *image_path)
{
    char bytes[96];
    int length;
    (void)ctx;
    s_error[0] = 0;
    /* Ordinary UI-thread commit, exactly one delegation. Common diagnostics
     * and controller/settings ownership remain in the shared provider. */
    if (s_base && s_base->commit && !s_base->commit(s_base->ctx, image_path)) return 0;
    if (!*s_settings) {
        COPY(s_error, "Could not locate the language preference file.");
        return 0;
    }
    length = snprintf(bytes, sizeof bytes, "format=1\nenabled=%d\nlanguage=en\n", s_requested != 0);
    if (length < 0 || (size_t)length >= sizeof bytes) return 0;
    if (same_file(bytes, (size_t)length)) return 1;
    if (!genesis_atomic_file_store(s_settings, bytes, (size_t)length)) {
        COPY(s_error, "Could not save the language preference. Your previous preference is unchanged.");
        return 0;
    }
    return 1;
}

static const char *last_error(void *ctx)
{
    (void)ctx;
    if (s_error[0]) return s_error;
    return s_base && s_base->last_error ? s_base->last_error(s_base->ctx) : "";
}

const RecompLauncherCModProvider *puyo_localization_mods(const RecompLauncherCModProvider *base)
{
    static RecompLauncherCModProvider provider;
    if (base == &provider) return &provider;
    s_base = base;
    if (base) provider = *base;
    else memset(&provider, 0, sizeof provider);
    /* Keep base->ctx: copied optional callbacks still receive their own
     * context. Our callbacks use title-local staged state, never that ctx. */
    provider.package_count = packages;
    provider.package_get = package_get;
    provider.option_get = option_get;
    provider.choice_get = choice_get;
    provider.version_count = version_count;
    provider.version_get = version_get;
    provider.remove_package = remove_package;
    provider.set_enabled = set_enabled;
    provider.select_version = select_version;
    provider.set_option = set_option;
    provider.commit = commit;
    provider.last_error = last_error;
    provider.feature_count = features;
    provider.feature_get = feature_get;
    provider.feature_option_get = feature_option_get;
    provider.feature_choice_get = feature_choice_get;
    provider.feature_enable = feature_enable;
    provider.feature_set_option = feature_set_option;
    provider.diagnostic_count = diagnostic_count;
    provider.diagnostic_get = diagnostic_get;
    provider.feature_resource_count = resource_count;
    provider.feature_resource_get = resource_get;
    provider.feature_resource_set_path = resource_set;
    /* This title has no preparation or input-resource work. Never place the
     * complete common commit chain on a worker or run it on launcher open. */
    provider.commit_worker_safe = 0;
    provider.commit_with_progress = NULL;
    provider.try_commit = NULL;
    provider.preparation_revision = NULL;
    provider.prepare_with_progress = NULL;
    return &provider;
}

#undef BASE
#undef COPY
#else
const struct RecompLauncherCModProvider *puyo_localization_mods(
    const struct RecompLauncherCModProvider *base)
{
    return base;
}
#endif
