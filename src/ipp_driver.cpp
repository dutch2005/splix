// SPDX-License-Identifier: GPL-2.0-only
#include "ipp_driver.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <strings.h>

namespace SP {
const Model* findModel(const char* id) noexcept
{
    if (id)
        for (const auto& model : models())
            if (!std::strcmp(id, model.id)) return &model;
    return nullptr;
}

namespace {
void identify(pappl_printer_t* printer, pappl_identify_actions_t actions, const char*)
{
    if (!(actions & PAPPL_IDENTIFY_ACTIONS_DISPLAY)) return;
    // Show a local indication on the print server. Never echo client-supplied text.
    const auto* model = findModel(papplPrinterGetDriverName(printer));
    std::fprintf(stderr, "SpliX Identify-Printer #%d (%s)\n", papplPrinterGetID(printer),
                 model ? model->name : "unknown");
}

struct DeviceID {
    cups_option_t* fields = nullptr;
    int count;
    explicit DeviceID(const char* id) : count(papplDeviceParseID(id, &fields)) {}
    ~DeviceID() { cupsFreeOptions(count, fields); }
    const char* get(const char* key, const char* alternative) const {
        const auto* value = cupsGetOption(key, count, fields);
        return value ? value : cupsGetOption(alternative, count, fields);
    }
};
}

const char* matchDevice(const char*, const char*, const char* deviceId, void*)
{
    if (!deviceId) return nullptr;
    DeviceID actual(deviceId);
    const char* make = actual.get("MFG", "MANUFACTURER");
    const char* name = actual.get("MDL", "MODEL");
    if (!make || !name || !*make || !*name) return nullptr;
    // Do not guess by command set. SPL covers incompatible printer families.
    for (const auto& model : models()) {
        if (!model.deviceId) continue;
        DeviceID known(model.deviceId);
        const char* manufacturer = known.get("MFG", "MANUFACTURER");
        const char* product = known.get("MDL", "MODEL");
        if (manufacturer && product && !strcasecmp(make, manufacturer) &&
            !strcasecmp(name, product)) return model.id;
    }
    // Some USB identifiers append " Series" to the exact product name.
    // Prefer a registered device ID or the full model name in case of ambiguity.
    std::string_view shortName(name);
    if (shortName.size() > 7 && !strcasecmp(name + shortName.size() - 7, " Series"))
        shortName.remove_suffix(7);
    const char* series = nullptr;
    for (const auto& model : models()) {
        std::string_view full(model.name);
        auto pos = full.find(' ');
        if (pos == full.npos || pos != std::strlen(make) ||
            strncasecmp(make, model.name, pos)) continue;
        const char* product = model.name + pos + 1;
        if (!strcasecmp(name, product)) return model.id;
        if (shortName.size() == std::strlen(product) &&
            !strncasecmp(name, product, shortName.size())) series = model.id;
    }
    return series;
}

bool configureDriver(pappl_system_t*, const char* id, const char*, const char*,
                     pappl_pr_driver_data_t* data, ipp_t** attrs, void*)
{
    const auto* model = findModel(id);
    if (!model || !data || model->resolutions.size() > PAPPL_MAX_RESOLUTION)
        return false;
    auto& d = *data;
    installCallbacks(d);
    d.identify_cb = identify;
    d.identify_supported = d.identify_default = PAPPL_IDENTIFY_ACTIONS_DISPLAY;
    if (attrs) {
        if (!*attrs) *attrs = ippNew();
        if (!*attrs || !ippAddBoolean(*attrs, IPP_TAG_PRINTER,
                                      "preferred-attributes-supported", false)) return false;
    }
    std::snprintf(d.make_and_model, sizeof d.make_and_model, "%s", model->name);
    d.ppm = model->ppm;
    d.kind = PAPPL_KIND_DOCUMENT | PAPPL_KIND_ENVELOPE;
    d.color_supported = PAPPL_COLOR_MODE_MONOCHROME;
    d.color_default = PAPPL_COLOR_MODE_MONOCHROME;
    d.raster_types = PAPPL_PWG_RASTER_TYPE_SGRAY_8;
    if (model->color) {
        d.ppm_color = model->ppm;
        d.color_supported |= PAPPL_COLOR_MODE_COLOR | PAPPL_COLOR_MODE_AUTO;
        d.color_default = PAPPL_COLOR_MODE_AUTO;
        d.raster_types |= PAPPL_PWG_RASTER_TYPE_SRGB_8;
    }
    d.duplex = model->duplex ? PAPPL_DUPLEX_NORMAL : PAPPL_DUPLEX_NONE;
    d.sides_default = d.sides_supported = PAPPL_SIDES_ONE_SIDED;
    if (model->duplex)
        d.sides_supported |= PAPPL_SIDES_TWO_SIDED_SHORT_EDGE | PAPPL_SIDES_TWO_SIDED_LONG_EDGE;
    d.num_resolution = 0;
    for (const auto& res : model->resolutions) {
        d.x_resolution[d.num_resolution] = res.x;
        d.y_resolution[d.num_resolution++] = res.y;
    }
    d.x_default = d.y_default = 600;
    d.left_right = static_cast<int>(std::ceil(model->marginX * 2540.0 / 72.0));
    d.bottom_top = static_cast<int>(std::ceil(model->marginY * 2540.0 / 72.0));
    static_assert(std::size(mediaSizes) <= PAPPL_MAX_MEDIA);
    d.num_media = 0;
    for (const auto& media : mediaSizes) d.media[d.num_media++] = media.name;
    d.num_source = 2;
    d.source[0] = "main";
    d.source[1] = "manual";
    d.num_type = 1;
    d.type[0] = "stationery";
    auto& ready = d.media_ready[0];
    ready.left_margin = ready.right_margin = d.left_right;
    ready.bottom_margin = ready.top_margin = d.bottom_top;
    ready.size_width = mediaSizes[0].width;
    ready.size_length = mediaSizes[0].length;
    std::snprintf(ready.size_name, sizeof ready.size_name, "%s", mediaSizes[0].name);
    std::snprintf(ready.source, sizeof ready.source, "%s", d.source[0]);
    std::snprintf(ready.type, sizeof ready.type, "%s", d.type[0]);
    d.media_default = ready;
    return true;
}
}
