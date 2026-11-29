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

enum class ClearKind { Word, String, Comma, LeftParen, RightParen, Terminator };

struct ClearToken
{
    ClearKind kind;
    std::string text;
};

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
    ClearToken clearToken();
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

bool isClearSpace(unsigned int value)
{
    return std::string_view(" \b\t\r\n\v\f").find(static_cast<char>(value)) != std::string_view::npos;
}

bool isClearNull(unsigned int value)
{
    return value == '_' || value == '$';
}

char upperAscii(unsigned int value)
{
    return static_cast<char>(value >= 'a' && value <= 'z' ? value - 'a' + 'A' : value);
}

void StreamReader::skipClearSpace()
{
    for (;;)
    {
        const unsigned int value = peek();
        if (isClearSpace(value) || isClearNull(value))
            octet();
        else if (value == '%')
        {
            octet();
            while (octet() != '%')
            {
            }
        }
        else
            return;
    }
}

ClearToken StreamReader::clearToken()
{
    skipClearSpace();
    const unsigned int first = peek();
    switch (first)
    {
    case ';':
    case '/':
        octet();
        return {ClearKind::Terminator, {}};
    case ',':
        octet();
        return {ClearKind::Comma, {}};
    case '(':
        octet();
        return {ClearKind::LeftParen, {}};
    case ')':
        octet();
        return {ClearKind::RightParen, {}};
    case '\'':
    case '"':
    {
        octet();
        std::string text;
        for (;;)
        {
            const unsigned int value = octet();
            if (value == first)
            {
                if (peek() != first)
                    return {ClearKind::String, std::move(text)};
                octet();
            }
            text.push_back(static_cast<char>(value));
        }
    }
    default:
    {
        std::string text;
        for (unsigned int value = first; !isClearSpace(value) &&
            std::string_view("%;/,()'\"").find(static_cast<char>(value)) == std::string_view::npos;
            value = peek())
        {
            octet();
            if (!isClearNull(value))
                text.push_back(upperAscii(value));
        }
        return {ClearKind::Word, std::move(text)};
    }
    }
}

Element StreamReader::nextClear()
{
    m_element.reset();
    const ClearToken name = clearToken();
    if (name.kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected a clear-text element name");
    if (name.text == "BEGMF")
        m_element = ElementId{0, 1};
    else if (name.text == "ENDMF")
        m_element = ElementId{0, 2};
    else
        fail(ReadErrorKind::Unsupported, "Unsupported CGM command");

    std::vector<ClearToken> parameters;
    for (ClearToken token = clearToken(); token.kind != ClearKind::Terminator; token = clearToken())
        parameters.push_back(std::move(token));

    if (m_element->elementId == 1)
    {
        if (parameters.size() != 1 || parameters.front().kind != ClearKind::String)
            fail(ReadErrorKind::Malformed, "Expected a quoted metafile identifier");
        return BeginMetafile{std::move(parameters.front().text)};
    }
    if (!parameters.empty())
        fail(ReadErrorKind::Malformed, "Unexpected END METAFILE parameters");
    m_finished = true;
    return EndMetafile{};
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
