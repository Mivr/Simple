#ifndef LIB_DRV_ROOT_ROOT_H
#define LIB_DRV_ROOT_ROOT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetting.h"
#include "lib/rt/evhost/evhost.h"

typedef enum {
    ROOT_DRIVER_SOCKET = 1,
    ROOT_DRIVER_HTTPS,
    ROOT_DRIVER_BLOBS,
    ROOT_DRIVER_CONSOLE,
    ROOT_DRIVER_CLOCK,
    ROOT_DRIVER_DROP
} root_driver;

typedef struct root_binding {
    uint16_t system;
    uint16_t kind;
    uint16_t reply;
    uint8_t driver;
    uint8_t reserved;
} root_binding;

typedef bool (*root_check_fn)(void *context, char *problem, uint32_t capacity);

typedef struct root_config {
    const evhost_config *host;
    const char *program;
    const root_binding *bindings;
    root_check_fn check;
    void *check_context;
    uint16_t binding_count;
    uint16_t front;
    uint16_t issuer_kind;
    uint16_t setting_count;
    const char *keys_selector;
    const char *endpoints_selector;
    const char *pace_selector;
    const root_setting *settings;
    uint8_t clock_mode;
} root_config;

int32_t root_main(const root_config *config, int32_t count, char **words);

#endif
