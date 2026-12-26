// Split by PPD ownership and value responsibility.
#include "ppdfile_lifecycle.inc"
#include "ppdfile_lookup.inc"
#include "ppdvalue_storage.inc"
#include "ppdvalue_comparison.inc"

void PPDFile::PPDDeleter::operator()(ppd_file_t* p) const
{
    if (p) ppdClose(p);
}
