// SPDX-License-Identifier: GPL-2.0-only
#include "printer.h"
#include "splix_models.h"
#include "splix_media.h"

Printer::Printer() = default;
Printer::~Printer() = default;

Printer::Printer(const SP::Model& model, const SP::Media& media, bool manualFeed)
    : _model(model.name), _color(model.color), _qpdlVersion(model.qpdlVersion),
      _bandHeight(model.bandHeight), _specialBandWidth(model.specialBandWidth),
      _fixedBandWidth(model.fixedBandWidth), _packetSize(model.packetSize),
      _paperType(media.code), _paperSource(manualFeed ? 2 : 1),
      _unknownByte1(model.header[0]), _unknownByte2(model.header[1]),
      _unknownByte3(model.header[2]),
      _pageWidth(static_cast<float>(media.width) * 72.0f / 2540.0f),
      _pageHeight(static_cast<float>(media.length) * 72.0f / 2540.0f),
      _hardMarginX(model.marginX), _hardMarginY(model.marginY) {}
