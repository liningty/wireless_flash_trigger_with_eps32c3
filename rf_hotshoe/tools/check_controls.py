#!/usr/bin/env python3
"""Compile the RF/settings/touch regressions on a host C compiler."""
import os
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]

with TemporaryDirectory(prefix="godox-controls-") as directory:
    path = Path(directory)
    (path / "freertos").mkdir()
    (path / "esp_err.h").write_text("""#pragma once
typedef int esp_err_t;
enum { ESP_OK=0, ESP_FAIL=-1, ESP_ERR_INVALID_ARG=1, ESP_ERR_INVALID_STATE=2, ESP_ERR_NO_MEM=3,
       ESP_ERR_NVS_NO_FREE_PAGES=4354, ESP_ERR_NVS_NEW_VERSION_FOUND=4355 };
#define ESP_ERROR_CHECK(x) ((void)(x))
""")
    (path / "freertos/FreeRTOS.h").write_text("#pragma once\n#define portMAX_DELAY 0\n")
    (path / "freertos/semphr.h").write_text("""#pragma once
typedef int SemaphoreHandle_t;
#define xSemaphoreCreateMutex() 1
#define xSemaphoreTake(lock, wait) ((void)(lock), (void)(wait))
#define xSemaphoreGive(lock) ((void)(lock))
""")
    (path / "nvs.h").write_text("""#pragma once
#include <stddef.h>
#include "esp_err.h"
typedef int nvs_handle_t;
#define NVS_READWRITE 1
#define nvs_open(name, mode, storage) (*(storage) = 1, (void)(name), (void)(mode), ESP_OK)
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out, size_t *size);
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length);
esp_err_t nvs_commit(nvs_handle_t handle);
""")
    (path / "nvs_flash.h").write_text("#pragma once\n#define nvs_flash_init() ESP_OK\n#define nvs_flash_erase() ESP_OK\n")
    executable = path / "controls"
    run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
         "-I", str(path), "-I", "main", "main/settings.c", "main/godox_property.c",
         "main/ui_view.c", "tests/controls.c", "-o", str(executable)], cwd=ROOT, check=True)
    run([str(executable)], check=True)
