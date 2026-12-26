/*
 * 	    bandplane.cpp             (C) 2006-2008, Aurélien Croc (AP²C)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; version 2 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the
 *  Free Software Foundation, Inc.,
 *  51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 *  $Id$
 *
 */
#include "bandplane.h"
#include "swap_io.h"
#include <numeric>

/*
 * Constructeur - Destructeur
 * Init - Uninit
 */
// LIFECYCLE: Standard constructors and destructors are defaulted in the header via member initializers.


/*
 * Enregistrement des données
 * Set data
 */
void BandPlane::setData(std::vector<uint8_t> data)
{
    _data = std::move(data);
    _checksum = std::accumulate(_data.begin(), _data.end(), 0U);
}



/*
 * Mise sur disque / Rechargement
 * Swapping / restoring
 */
SP::Result<> BandPlane::swapToDisk(int fd)
{
    const size_t size = _data.size();

    if (!SP::Swap::writeFields(fd, _colorNr, size) ||
        !SP::Swap::writeAll(fd, _data.data(), size) ||
        !SP::Swap::writeFields(fd, _checksum, _endian, _compression))
        return SP::Unexpected(SP::Error::IOError);

    return {};
}

SP::Result<std::unique_ptr<BandPlane>> BandPlane::restoreIntoMemory(int fd)
{
    auto plane = std::make_unique<BandPlane>();
    size_t size = 0;

    if (!SP::Swap::readFields(fd, plane->_colorNr, size))
        return SP::Unexpected(SP::Error::IOError);

    // Safety check: 512MB cap for cached planes
    if (size > 1024 * 1024 * 512) {
        return SP::Unexpected(SP::Error::InconsistentData);
    }

    try {
        plane->_data.resize(size);
    } catch (const std::bad_alloc&) {
        return SP::Unexpected(SP::Error::MemoryError);
    }

    if (!SP::Swap::readAll(fd, plane->_data.data(), size) ||
        !SP::Swap::readFields(fd, plane->_checksum, plane->_endian, plane->_compression))
        return SP::Unexpected(SP::Error::IOError);

    return plane;
}

/* vim: set expandtab tabstop=4 shiftwidth=4 smarttab tw=80 cin enc=utf8: */
