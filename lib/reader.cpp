#include <cgm/reader.h>

#include <istream>

namespace cgm
{

ReadError::ReadError(ReadErrorKind kind, ReadLocation location, std::optional<ElementId> element,
    const char *message)
    : std::runtime_error(message), kind(kind), location(location), element(element)
{
}

namespace
{

class StreamReader final : public MetafileReader
{
public:
    explicit StreamReader(std::istream &stream) : m_stream(stream)
    {
    }

    std::optional<Element> next() override;

private:
    unsigned int octet();
    [[noreturn]] void fail(ReadErrorKind kind, const char *message) const;

    std::istream &m_stream;
    ReadLocation m_location;
    std::optional<ElementId> m_element;
};

[[noreturn]] void StreamReader::fail(ReadErrorKind kind, const char *message) const
{
    throw ReadError(kind, m_location, m_element, message);
}

unsigned int StreamReader::octet()
{
    const int value = m_stream.get();
    if (value == std::char_traits<char>::eof())
        fail(ReadErrorKind::Truncated, "Incomplete CGM command");

    ++m_location.offset;
    return static_cast<unsigned char>(value);
}

std::optional<Element> StreamReader::next()
{
    const unsigned int high = octet();
    const unsigned int header = (high << 8) | octet();
    m_element = ElementId{static_cast<int>(header >> 12), static_cast<int>((header >> 5) & 127)};
    const unsigned int length = header & 31;
    if (m_element->elementClass != 0 || m_element->elementId != 1 || length == 31)
        fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
    if (length == 0 || octet() != length - 1)
        fail(ReadErrorKind::Malformed, "Invalid BEGIN METAFILE string length");

    std::string identifier;
    for (unsigned int i = 1; i < length; ++i)
        identifier.push_back(static_cast<char>(octet()));
    return BeginMetafile{std::move(identifier)};
}

}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding)
{
    if (encoding != Encoding::Binary)
        throw ReadError(ReadErrorKind::Unsupported, {}, {}, "Unsupported CGM input encoding");
    return std::make_unique<StreamReader>(stream);
}

}
