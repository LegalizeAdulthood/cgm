#pragma once

#include <cgm/cgm.h>

#include <memory>
#include <sstream>

template <cgm::Encoding encoding>
struct WriterFixture
{
    std::ostringstream stream;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
};
