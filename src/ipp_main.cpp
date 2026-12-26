// SPDX-License-Identifier: GPL-2.0-only
#include "ipp_driver.h"
#include "version.h"

int main(int argc, char** argv)
{
    std::vector<pappl_pr_driver_t> drivers;
    for (const auto& model : SP::models())
        drivers.push_back({model.id, model.name, model.deviceId, nullptr});

    return papplMainloop(argc, argv, VERSION, nullptr, static_cast<int>(drivers.size()),
                         drivers.data(), SP::matchDevice, SP::configureDriver,
                         nullptr, nullptr, nullptr, nullptr, nullptr);
}
