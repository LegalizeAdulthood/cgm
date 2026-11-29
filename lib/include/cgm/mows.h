#pragma once

#include <cgm/cgm.h>
#include <memory>

namespace cgm
{

class MetafileOutputWorkstation
{
public:
    virtual ~MetafileOutputWorkstation() = default;
};

std::unique_ptr<MetafileOutputWorkstation> create(std::unique_ptr<MetafileWriter> writer, Encoding encoding);

}
