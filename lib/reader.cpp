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
    unsigned int binaryWord();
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
    int value = std::char_traits<char>::eof();
    try
    {
        value = m_stream.get();
    }
    catch (...)
    {
        if (!m_stream.fail())
            throw;
    }
    if (m_stream.fail() || value == std::char_traits<char>::eof())
    {
        if (!m_stream.bad() && m_stream.eof())
            fail(ReadErrorKind::Truncated, "Incomplete CGM command");
        fail(ReadErrorKind::IoFailure, "CGM stream read failed");
    }

    ++m_location.offset;
    return static_cast<unsigned char>(value);
}

unsigned int StreamReader::binaryWord()
{
    const unsigned int high = octet();
    return (high << 8) | octet();
}

std::optional<Element> StreamReader::next()
{
    m_element.reset();
    const unsigned int header = binaryWord();
    m_element = ElementId{static_cast<int>(header >> 12), static_cast<int>((header >> 5) & 127)};
    unsigned int partition = header & 31;
    if (partition == 31)
        partition = binaryWord();
    std::vector<std::uint8_t> data;
    for (;;)
    {
        const unsigned int length = partition & 32767;
        for (unsigned int i = 0; i < length; ++i)
            data.push_back(static_cast<std::uint8_t>(octet()));
        if ((partition & 32768) == 0)
            break;
        partition = binaryWord();
    }
    if (data.size() % 2 != 0 && octet() != 0)
        fail(ReadErrorKind::Malformed, "Nonzero CGM alignment octet");

    if (m_element->elementClass == 0 && m_element->elementId == 0)
        return NoOp{std::move(data)};
    if (m_element->elementClass != 0 || m_element->elementId != 1)
        fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
    if (data.empty() || data.front() != data.size() - 1)
        fail(ReadErrorKind::Malformed, "Invalid BEGIN METAFILE string length");
    return BeginMetafile{std::string(data.begin() + 1, data.end())};
}

}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding)
{
    if (encoding != Encoding::Binary)
        throw ReadError(ReadErrorKind::Unsupported, {}, {}, "Unsupported CGM input encoding");
    return std::make_unique<StreamReader>(stream);
}

}
