/**
 * @file ConfigStore.h
 * @brief fds-185 adapter over the ConfigStore library.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <ConfigStore.h>
#include <ConfigStoreCli.h>

#include "SerialCli.h"

namespace config {

    /* Return the Preferences-backed storage used by the store. */
    Storage &storage();

    /* Open the Preferences namespace used by the store. */
    bool openConfigStorage();

    /* Apply fds-185 defaults for keys that are not persisted. */
    void applyDefaults(ConfigStore &store);

    /* Register the fds-185 device password command. */
    void registerDeviceConfigCommands(cli::SerialCli &cli, ConfigStore &store);

    /* Verify a device password against the stored salted hash. */
    bool verifyDevicePassword(const ConfigStore &store, const char *password);

    /* Generate a salted hash, store it and end all web sessions. */
    bool setDevicePassword(ConfigStore &store, const char *password);
}
