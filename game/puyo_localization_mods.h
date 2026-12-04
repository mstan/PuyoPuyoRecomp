#ifndef PUYO_LOCALIZATION_MODS_H
#define PUYO_LOCALIZATION_MODS_H

struct RecompLauncherCModProvider;

#ifdef __cplusplus
extern "C" {
#endif

/* The requested choice is staged. The runtime latches it at game reset. */
void puyo_localization_load_settings(const char *settings_path);
int puyo_localization_requested(void);
const struct RecompLauncherCModProvider *puyo_localization_mods(
    const struct RecompLauncherCModProvider *base);

#ifdef __cplusplus
}
#endif

#endif
