// SPDX-License-Identifier: GPL-2.0-only
#include "splix_models.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace {
void require(bool ok, std::string_view message, std::string_view id = "catalog")
{
    if (!ok) {
        std::cerr << id << ": " << message << '\n';
        std::exit(1);
    }
}
} // namespace

int main()
{
    std::map<std::string_view, const SP::Model*> drivers;
    std::set<std::string_view> deviceIds;
    std::set<std::string_view> fixed;
    for (const auto& model : SP::models()) {
        require(drivers.emplace(model.id, &model).second, "duplicate driver name", model.id);
        if (model.deviceId) {
            require(deviceIds.emplace(model.deviceId).second, "ambiguous IEEE 1284 ID", model.id);
            require(std::string_view(model.deviceId).contains("MDL:"), "missing model ID", model.id);
        }
        require(std::ranges::count(model.resolutions, SP::Resolution{600, 600}) == 1,
                "missing or duplicated default resolution", model.id);
        std::pair<int, int> previous{};
        for (const auto& dpi : model.resolutions) {
            const auto current = std::pair{dpi.x, dpi.y};
            require(previous < current, "duplicated or unordered resolutions", model.id);
            previous = current;
            if (model.compression == 0x0d) {
                require(dpi.x == dpi.y && (dpi.x == 300 || dpi.x == 600),
                        "0x0d and its 0x0e fallback support only 300/600 dpi", model.id);
            }
        }
        require(model.bandHeight == 128 && model.ppm > 0, "invalid engine data", model.id);
        if (model.fixedBandWidth) fixed.emplace(model.id);
        if (model.compression == 0x13 || model.compression == 0x15) {
#ifdef DISABLE_JBIG
            require(false, "JBIG model registered without codec", model.id);
#else
            require(model.packetSize == 512 * 1024, "wrong JBIG packet size", model.id);
#endif
        } else {
            require(model.compression == 0x0d || model.compression == 0x11, "unknown codec", model.id);
        }
    }

    require(fixed == std::set<std::string_view>{
        "ml1510", "ml1520", "ml1610", "ml1630", "ml1640", "ml1710", "ml1740",
        "ml2240", "ml2250", "ml2251", "ml2510", "ph3117"}, "wrong fixed-bandwidth models");
    for (const auto* id : {"laser10x", "laser13x", "las100x", "las11xx", "ljm433", "ljm436"}) {
        const auto& hp = *drivers.at(id);
        require(hp.specialBandWidth && hp.qpdlVersion == 3 && !hp.duplex && hp.marginX == 12.5f,
                "unexpected HP engine", id);
    }
    const auto* xerox = drivers.at("ph3020")->deviceId;
    require(xerox && std::string_view(xerox).contains("MDL:Phaser 3020;"), "missing Phaser 3020 ID");
    require(!drivers.at("ml2010")->duplex && drivers.at("ml3051nd")->duplex,
            "manual and hardware duplex confused");
    require(drivers.at("clp500")->color && drivers.at("clp500")->compression == 0x11,
            "non-JBIG color model missing");
#ifdef DISABLE_JBIG
    require(drivers.size() == 91, "unexpected non-JBIG model count");
#else
    require(drivers.size() == 104, "unexpected model count");
    require(drivers.at("clp310")->compression == 0x15 &&
            drivers.at("clp310n")->compression == 0x13, "CLP-310 variants confused");
    require(!drivers.at("ml1860")->color && drivers.at("ml1860")->compression == 0x15,
            "wrong mono JBIG profile");
#endif
}
