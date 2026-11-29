#include <cgm/reader.h>

#include <exception>
#include <istream>
#include <string_view>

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
    StreamReader(std::istream &stream, Encoding encoding) : m_stream(stream), m_encoding(encoding)
    {
        if (encoding == Encoding::ClearText)
            m_location = {0, 1, 1};
    }

    std::optional<Element> next() override;

private:
    Element nextBinary();
    Element nextClear();
    int readCharacter(bool consume);
    unsigned int peek();
    void skipClearSpace();
    unsigned int octet();
    std::string binaryString(const std::vector<std::uint8_t> &data) const;
    unsigned int binaryWord();
    [[noreturn]] void fail(ReadErrorKind kind, const char *message) const;

    std::istream &m_stream;
    Encoding m_encoding;
    bool m_afterCarriageReturn = false;
    ReadLocation m_location;
    std::optional<ElementId> m_element;
    std::exception_ptr m_failure;
    bool m_finished = false;
};

[[noreturn]] void StreamReader::fail(ReadErrorKind kind, const char *message) const
{
    throw ReadError(kind, m_location, m_element, message);
}

int StreamReader::readCharacter(bool consume)
{
    int value = std::char_traits<char>::eof();
    try
    {
        value = consume ? m_stream.get() : m_stream.peek();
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

    return value;
}

unsigned int StreamReader::peek()
{
    return static_cast<unsigned char>(readCharacter(false));
}

unsigned int StreamReader::octet()
{
    const unsigned int value = static_cast<unsigned char>(readCharacter(true));
    ++m_location.offset;
    if (m_encoding == Encoding::ClearText)
    {
        if (value == '\r' || value == '\n')
        {
            if (value == '\r' || !m_afterCarriageReturn)
                ++m_location.line;
            m_location.column = 1;
        }
        else
            ++m_location.column;
        m_afterCarriageReturn = value == '\r';
    }
    return value;
}

void StreamReader::skipClearSpace()
{
    while (std::string_view(" \t\r\n").find(static_cast<char>(peek())) != std::string_view::npos)
        octet();
}

Element StreamReader::nextClear()
{
    m_element.reset();
    skipClearSpace();
    std::string word;
    while (peek() >= 'A' && peek() <= 'Z')
        word.push_back(static_cast<char>(octet()));

    if (word == "BEGMF")
    {
        m_element = ElementId{0, 1};
        skipClearSpace();
        if (octet() != '\'')
            fail(ReadErrorKind::Malformed, "Expected a quoted metafile identifier");
        std::string identifier;
        for (unsigned int value = octet(); value != '\''; value = octet())
            identifier.push_back(static_cast<char>(value));
        skipClearSpace();
        const unsigned int terminator = octet();
        if (terminator != ';' && terminator != '/')
            fail(ReadErrorKind::Malformed, "Expected a clear-text terminator");
        return BeginMetafile{std::move(identifier)};
    }
    if (word == "ENDMF")
    {
        m_element = ElementId{0, 2};
        skipClearSpace();
        const unsigned int terminator = octet();
        if (terminator != ';' && terminator != '/')
            fail(ReadErrorKind::Malformed, "Expected a clear-text terminator");
        m_finished = true;
        return EndMetafile{};
    }
    fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
}

unsigned int StreamReader::binaryWord()
{
    const unsigned int high = octet();
    return (high << 8) | octet();
}

std::string StreamReader::binaryString(const std::vector<std::uint8_t> &data) const
{
    if (data.empty())
        fail(ReadErrorKind::Malformed, "Missing binary string length");

    std::size_t position = 1;
    unsigned int count = data.front();
    std::string value;
    bool continued = count == 255;
    do
    {
        if (continued)
        {
            if (data.size() - position < 2)
                fail(ReadErrorKind::Malformed, "Incomplete binary string count");
            count = (static_cast<unsigned int>(data[position]) << 8) | data[position + 1];
            position += 2;
            continued = (count & 32768) != 0;
            count &= 32767;
        }
        if (count > data.size() - position)
            fail(ReadErrorKind::Malformed, "Incomplete binary string data");
        value.append(reinterpret_cast<const char *>(data.data() + position), count);
        position += count;
    } while (continued);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected data after binary string");
    return value;
}

std::optional<Element> StreamReader::next()
{
    if (m_failure)
        std::rethrow_exception(m_failure);
    if (m_finished)
        return std::nullopt;

    try
    {
        return m_encoding == Encoding::Binary ? nextBinary() : nextClear();
    }
    catch (const ReadError &)
    {
        m_failure = std::current_exception();
        throw;
    }
}

Element StreamReader::nextBinary()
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
    if (m_element->elementClass == 0 && m_element->elementId == 2)
    {
        if (!data.empty())
            fail(ReadErrorKind::Malformed, "Unexpected END METAFILE parameters");
        m_finished = true;
        return EndMetafile{};
    }
    if (m_element->elementClass != 0 || m_element->elementId != 1)
        fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
    return BeginMetafile{binaryString(data)};
}

}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding)
{
    if (encoding != Encoding::Binary && encoding != Encoding::ClearText)
        throw ReadError(ReadErrorKind::Unsupported, {}, {}, "Unsupported CGM input encoding");
    return std::make_unique<StreamReader>(stream, encoding);
}

}
