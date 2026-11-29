#include "WriterFixture.h"

#include <catch2/catch.hpp>

#include "../lib/gksws.h"

#include <array>
#include <cstdio>

#ifdef _WIN32
#include <io.h>
#endif
#include <clocale>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

using ClearTextWriterFixture = WriterFixture<cgm::Encoding::ClearText>;

struct NumericLocaleWriterFixture : ClearTextWriterFixture
{
    std::string previousLocale = std::setlocale(LC_NUMERIC, nullptr);

    ~NumericLocaleWriterFixture()
    {
        std::setlocale(LC_NUMERIC, previousLocale.c_str());
    }
};

template <typename T>
struct ClearTextCase
{
    T value;
    const char *expected;
};

}

TEST_CASE("GKS writes an indexed clear-text cell array", "[clear-text][gks]")
{
    const char path[] = "gks-indexed-cell-array-test.cgm";
    const auto closeFile = [&path](std::FILE *handle)
    {
        std::fclose(handle);
        std::remove(path);
    };
    const std::unique_ptr<std::FILE, decltype(closeFile)> file(std::fopen(path, "w+b"), closeFile);
    REQUIRE(file);
#ifdef _WIN32
    const int descriptor = _fileno(file.get());
#else
    const int descriptor = fileno(file.get());
#endif
    int workstation[]{0, descriptor, 8};
    int cells[]{2, 3};
    double worldX[]{0, 1};
    double worldY[]{0, 1};
    void *context = nullptr;
    gks_drv_cgm(Function::OpenWorkstation, 0, 0, 0, workstation, 0, nullptr, 0, nullptr, 0, nullptr, &context);
    gks_drv_cgm(Function::ActivateWorkstation, 0, 0, 0, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, &context);

    gks_drv_cgm(Function::CellArray, 2, 1, 2, cells, 2, worldX, 2, worldY, 0, nullptr, &context);
    gks_drv_cgm(Function::CloseWorkstation, 0, 0, 0, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, &context);

    REQUIRE(std::fseek(file.get(), 0, SEEK_END) == 0);
    const long length = std::ftell(file.get());
    REQUIRE(length > 0);
    std::string output(static_cast<std::size_t>(length), '\0');
    std::rewind(file.get());
    REQUIRE(std::fread(&output[0], 1, output.size(), file.get()) == output.size());
    REQUIRE(output.find("ColrMode Indexed;\n") != std::string::npos);
    REQUIRE(output.find("CellArray 0,0 32767,32767 32767,0 2 1 0\n 2, 3;\nEndPic;\nEndMF;\n") != std::string::npos);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes begin metafile", "[clear-text]")
{
    writer->beginMetafile("cgm unit test");

    REQUIRE(stream.str() == "BegMF \"cgm unit test\";\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text doubles quotes in metafile identifiers", "[clear-text]")
{
    writer->beginMetafile(R"(cgm "unit" test)");

    REQUIRE(stream.str() == R"(BegMF "cgm ""unit"" test";)""\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes end metafile", "[clear-text]")
{
    writer->endMetafile();

    REQUIRE(stream.str() == "EndMF;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes begin picture", "[clear-text]")
{
    writer->beginPicture("cgm unit test");

    REQUIRE(stream.str() == "BegPic \"cgm unit test\";\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes begin picture body", "[clear-text]")
{
    writer->beginPictureBody();

    REQUIRE(stream.str() == "BegPicBody;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes end picture", "[clear-text]")
{
    writer->endPicture();

    REQUIRE(stream.str() == "EndPic;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes metafile version", "[clear-text]")
{
    writer->metafileVersion(2);

    REQUIRE(stream.str() == "MFVersion 2;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes metafile description", "[clear-text]")
{
    writer->metafileDescription("this is a foo widget");

    REQUIRE(stream.str() == "MFDesc \"this is a foo widget\";\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text keeps doubled quotes together in a long description", "[clear-text][formatting]")
{
    const int prefixLength = GENERATE(69, 491);
    CAPTURE(prefixLength);
    const std::string prefix(prefixLength, 'x');
    const std::string suffix(1200, 'y');
    const std::string description = prefix + '"' + suffix;
    const std::string expected = "MFDesc \"" + prefix + "\"\"" + suffix + "\";\nEndMF;\n";

    writer->metafileDescription(description.c_str());
    writer->endMetafile();

    REQUIRE(stream.str() == expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text preserves format effectors in a font name", "[clear-text][formatting]")
{
    using namespace std::string_literals;

    const std::string name = "alpha\0\t%_$,;/'\r\nbeta"s;
    const std::string expected = "FontList \"alpha\0\t%_$,;/'\r\nbeta\";\n"s;

    writer->fontList({name});

    REQUIRE(stream.str() == expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes the VDC type", "[clear-text]")
{
    using Case = ClearTextCase<cgm::VdcType>;
    const Case test = GENERATE(
        Case{cgm::VdcType::Integer, "VDCType Integer;\n"},
        Case{cgm::VdcType::Real, "VDCType Real;\n"});

    writer->vdcType(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes integer precision", "[clear-text]")
{
    writer->intPrecisionClearText(1, 32767);

    REQUIRE(stream.str() == "IntegerPrec 1 32767;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes integer precision across the signed range", "[clear-text][integer]")
{
    const int minimum = std::numeric_limits<int>::min();
    const int maximum = std::numeric_limits<int>::max();

    writer->intPrecisionClearText(minimum, maximum);

    REQUIRE(stream.str() == "IntegerPrec -2147483648 2147483647;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text wraps an integer list between values", "[clear-text][integer]")
{
    const std::vector<int> cells(10, 1234567);
    const std::string expected =
        "CellArray 0,0 10,1 10,0 10 1 9999999\n"
        " 1234567, 1234567, 1234567, 1234567, 1234567, 1234567, 1234567, 1234567,\n"
        "    1234567, 1234567;\n";

    writer->cellArray({0, 0}, {10, 1}, {10, 0}, 9999999, 10, 1, cells.data());

    REQUIRE(stream.str() == expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes real precision", "[clear-text]")
{
    writer->realPrecisionClearText(-32767.f, 32767.f, 4);

    REQUIRE(stream.str() == "RealPrec -32767 32767 4;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text preserves the precision of finite real operands", "[clear-text][real]")
{
    using Case = ClearTextCase<float>;
    const Case test = GENERATE(
        Case{1.2345678f, "CharSpace 1.2345678;\n"},
        Case{1e-8f, "CharSpace 1e-08;\n"},
        Case{std::numeric_limits<float>::lowest(), "CharSpace -3.4028235e+38;\n"},
        Case{std::numeric_limits<float>::max(), "CharSpace 3.4028235e+38;\n"},
        Case{std::numeric_limits<float>::denorm_min(), "CharSpace 1e-45;\n"},
        Case{-0.0f, "CharSpace -0;\n"});

    writer->charSpacing(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(NumericLocaleWriterFixture, "Clear text writes a dot in a comma numeric locale", "[clear-text][real]")
{
    const char *locale = std::setlocale(LC_NUMERIC, "de-DE");
    if (!locale)
    {
        locale = std::setlocale(LC_NUMERIC, "de_DE.UTF-8");
    }
    if (!locale)
    {
        WARN("German numeric locale is unavailable");
        return;
    }
    REQUIRE(std::string(std::localeconv()->decimal_point) == ",");

    writer->charSpacing(1.5f);

    REQUIRE(stream.str() == "CharSpace 1.5;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text rejects non-finite real operands before emitting an element", "[clear-text][real]")
{
    const float value = GENERATE(
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN());

    REQUIRE_THROWS_AS(writer->realPrecisionClearText(-1.0f, value, 6), std::invalid_argument);
    writer->endMetafile();

    REQUIRE(stream.str() == "EndMF;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes index precision", "[clear-text]")
{
    writer->indexPrecisionClearText(0, 127);

    REQUIRE(stream.str() == "IndexPrec 0 127;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes color precision", "[clear-text]")
{
    writer->colorPrecisionClearText(255);

    REQUIRE(stream.str() == "ColrPrec 255;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes color index precision", "[clear-text]")
{
    writer->colorIndexPrecisionClearText(32767);

    REQUIRE(stream.str() == "ColrIndexPrec 32767;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes maximum color index", "[clear-text]")
{
    writer->maximumColorIndex(63);

    REQUIRE(stream.str() == "MaxColrIndex 63;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes color value extent", "[clear-text]")
{
    writer->colorValueExtent(0, 63, 0, 63, 0, 63);

    REQUIRE(stream.str() == "ColrValueExt 0 0 0 63 63 63;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes metafile element list", "[clear-text]")
{
    writer->metafileElementList();

    REQUIRE(stream.str() ==
        "MFElemList \"BegMF EndMF BegPic BegPicBody EndPic MFVersion MFDesc VDCType \n"
        "   IntegerPrec RealPrec IndexPrec ColrPrec ColrIndexPrec MaxColrIndex \n"
        "   ColrValueExt MFElemList FontList CharCoding ScaleMode ColrMode \n"
        "   LineWidthMode MarkerSizeMode VDCExt BackColr VDCIntegerPrec Transparency \n"
        "   ClipRect Clip Line Marker Text Polygon CellArray LineType LineWidth \n"
        "   LineColr MarkerType MarkerSize MarkerColr TextFontIndex TextPrec CharExpan \n"
        "   CharSpace TextColr CharHeight CharOri TextPath TextAlign IntStyle FillColr \n"
        "   HatchIndex PatIndex ColrTable\";\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text translates explicit element IDs to their names", "[clear-text]")
{
    writer->metafileElementList({{0, 1}, {4, 1}});

    REQUIRE(stream.str() == "MFElemList \"BegMF Line\";\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes font list", "[clear-text]")
{
    std::vector<std::string> fonts{"Hershey Simplex", "Hershey Roman"};

    writer->fontList(fonts);

    REQUIRE(stream.str() == R"(FontList "Hershey Simplex", "Hershey Roman";)" "\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text doubles quotes in font names", "[clear-text]")
{
    std::vector<std::string> fonts{R"(Hershey "Simplex")", "Hershey Roman"};

    writer->fontList(fonts);

    REQUIRE(stream.str() == R"(FontList "Hershey ""Simplex""", "Hershey Roman";)" "\n");
}

// character set list
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes character coding announcer", "[clear-text]")
{
    writer->characterCodingAnnouncer(cgm::CharCodeAnnouncer::Extended8Bit);

    REQUIRE(stream.str() == "CharCoding Extd8Bit;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes scaling mode", "[clear-text]")
{
    using Case = ClearTextCase<cgm::ScalingMode>;
    const Case test = GENERATE(
        Case{cgm::ScalingMode::Abstract, "ScaleMode Abstract 1;\n"},
        Case{cgm::ScalingMode::Metric, "ScaleMode Metric 1;\n"});

    writer->scalingMode(test.value, 1.0f);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes color selection mode", "[clear-text]")
{
    using Case = ClearTextCase<cgm::ColorMode>;
    const Case test = GENERATE(
        Case{cgm::ColorMode::Indexed, "ColrMode Indexed;\n"},
        Case{cgm::ColorMode::Direct, "ColrMode Direct;\n"});

    writer->colorSelectionMode(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes line width specification mode", "[clear-text]")
{
    using Case = ClearTextCase<cgm::SpecificationMode>;
    const Case test = GENERATE(
        Case{cgm::SpecificationMode::Absolute, "LineWidthMode Abs;\n"},
        Case{cgm::SpecificationMode::Scaled, "LineWidthMode Scaled;\n"});

    writer->lineWidthSpecificationMode(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes marker size specification mode", "[clear-text]")
{
    using Case = ClearTextCase<cgm::SpecificationMode>;
    const Case test = GENERATE(
        Case{cgm::SpecificationMode::Absolute, "MarkerSizeMode Abs;\n"},
        Case{cgm::SpecificationMode::Scaled, "MarkerSizeMode Scaled;\n"});

    writer->markerSizeSpecificationMode(test.value);

    REQUIRE(stream.str() == test.expected);
}

// edge width specification mode
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes vdc extent", "[clear-text]")
{
    writer->vdcExtent(0, 0, 640, 480);

    REQUIRE(stream.str() == "VDCExt 0,0 640,480;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes background color", "[clear-text]")
{
    writer->backgroundColor(128, 64, 128);

    REQUIRE(stream.str() == "BackColr 128 64 128;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes vdc integer precision", "[clear-text]")
{
    writer->vdcIntegerPrecisionClearText(-128, 128);

    REQUIRE(stream.str() == "VDCIntegerPrec -128 128;\n");
}

// vdc real precision
// auxiliary color
// transparency
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes clip rectangle", "[clear-text]")
{
    writer->clipRectangle(20, 20, 64, 64);

    REQUIRE(stream.str() == "ClipRect 20,20 64,64;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes clip indicator", "[clear-text]")
{
    writer->clipIndicator(true);

    REQUIRE(stream.str() == "Clip On;\n");
}


TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text writes fractional VDC points", "[clear-text][vdc]")
{
    writer->vdcType(cgm::VdcType::Real);
    writer->vdcRealPrecisionClearText(-3.5, 4.25, 12);
    const std::string prefix = stream.str();

    writer->polylineReal({{1.125, -2.25}, {cgm::FixedPointReal{0, 1}, 3.5}});

    CHECK(prefix == "VDCType Real;\nVDCRealPrec -3.5 4.25 12;\n");
    CHECK(stream.str() == prefix + "Line 1.125,-2.25 0.00000000023283064365386962890625,3.5;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text rejects conflicting polyline coordinate types", "[clear-text][vdc]")
{
    const bool real = GENERATE(false, true);
    writer->vdcType(real ? cgm::VdcType::Real : cgm::VdcType::Integer);
    const std::string before = stream.str();

    if (real)
        CHECK_THROWS_AS(writer->polyline({{0, 0}, {1, 1}}), std::logic_error);
    else
        CHECK_THROWS_AS(writer->polylineReal({{0.0, 0.0}, {1.0, 1.0}}), std::logic_error);

    CHECK(stream.str() == before);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text validates real VDC precision before writing", "[clear-text][vdc]")
{
    const auto values = GENERATE(table<double, double, int>({{1, 0, 4}, {-1, 1, 0}}));
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->vdcRealPrecisionClearText(std::get<0>(values),
        std::get<1>(values), std::get<2>(values)), std::invalid_argument);

    CHECK(stream.str() == before);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes polyline", "[clear-text]")
{
    const std::vector<cgm::Point<int>> points{{10, 10}, {20, 20}};

    writer->polyline(points);

    REQUIRE(stream.str() == "Line 10,10 20,20;\n");
}

// disjoint polyline
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text wraps a long point list between operands", "[clear-text][formatting]")
{
    const std::vector<cgm::Point<int>> points(20, {123, 456});
    const std::string expected =
        "Line 123,456 123,456 123,456 123,456 123,456 123,456 123,456 123,456 123,456\n"
        "    123,456 123,456 123,456 123,456 123,456 123,456 123,456 123,456 123,456\n"
        "    123,456 123,456;\n";

    writer->polyline(points);

    REQUIRE(stream.str() == expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes polymarker", "[clear-text]")
{
    const std::vector<cgm::Point<int>> points{{10, 10}, {20, 20}};

    writer->polymarker(points);

    REQUIRE(stream.str() == "Marker 10,10 20,20;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes text", "[clear-text]")
{
    writer->text({10, 10}, cgm::TextFlag::Final, "Hello, world!");

    REQUIRE(stream.str() == "Text 10,10 Final \"Hello, world!\";\n");
}

// restricted text
// append text
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes polygon", "[clear-text]")
{
    const std::vector<cgm::Point<int>> points{{10, 10}, {20, 10}, {20, 20}, {10, 20}};

    writer->polygon(points);

    REQUIRE(stream.str() == "Polygon 10,10 20,10 20,20 10,20;\n");
}

// polygon set
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes cell array", "[clear-text]")
{
    std::array<int, 16> cellArray{0, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 0};

    writer->cellArray({0, 0}, {10, 0}, {10, 10}, 16, 4, 4, cellArray.data());

    REQUIRE(stream.str() == "CellArray 0,0 10,0 10,10 4 4 16\n"
        " 0, 0, 0, 0\n"
        " 0, 1, 0, 0\n"
        " 0, 0, 1, 0\n"
        " 0, 0, 0, 0;\n");
}

// generalized drawing primitive
// rectangle
// circle
// circular arc 3 point
// circular arc 3 point close
// circular arc center
// circular arc center close
// ellipse
// elliptical arc
// elliptical arc close
// line bundle index
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes line type", "[clear-text]")
{
    writer->lineType(1);

    REQUIRE(stream.str() == "LineType 1;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes line width", "[clear-text]")
{
    writer->lineWidth(1.0f);

    REQUIRE(stream.str() == "LineWidth 1;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text writes absolute integer VDC sizes as integers", "[clear-text]")
{
    writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->markerSizeSpecificationMode(cgm::SpecificationMode::Absolute);

    writer->lineWidth(100000000.0f);
    writer->markerSize(100000000.0f);

    REQUIRE(stream.str() == "LineWidthMode Abs;\nMarkerSizeMode Abs;\nLineWidth 100000000;\nMarkerSize 100000000;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes line color", "[clear-text]")
{
    writer->lineColor(6);

    REQUIRE(stream.str() == "LineColr 6;\n");
}

// marker bundle index
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes marker type", "[clear-text]")
{
    writer->markerType(6);

    REQUIRE(stream.str() == "MarkerType 6;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes marker size", "[clear-text]")
{
    writer->markerSize(0.1f);

    REQUIRE(stream.str() == "MarkerSize 0.1;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes marker color", "[clear-text]")
{
    writer->markerColor(6);

    REQUIRE(stream.str() == "MarkerColr 6;\n");
}

// text bundle index
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes text font index", "[clear-text]")
{
    writer->textFontIndex(6);

    REQUIRE(stream.str() == "TextFontIndex 6;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes text precision", "[clear-text]")
{
    using Case = ClearTextCase<cgm::TextPrecision>;
    const Case test = GENERATE(
        Case{cgm::TextPrecision::String, "TextPrec String;\n"},
        Case{cgm::TextPrecision::Character, "TextPrec Character;\n"},
        Case{cgm::TextPrecision::Stroke, "TextPrec Stroke;\n"});

    writer->textPrecision(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes character expansion factor", "[clear-text]")
{
    writer->charExpansion(0.1f);

    REQUIRE(stream.str() == "CharExpan 0.1;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes character spacing", "[clear-text]")
{
    writer->charSpacing(0.1f);

    REQUIRE(stream.str() == "CharSpace 0.1;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes text color", "[clear-text]")
{
    writer->textColor(6);

    REQUIRE(stream.str() == "TextColr 6;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes character height", "[clear-text]")
{
    writer->charHeight(12);

    REQUIRE(stream.str() == "CharHeight 12;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes character orientation", "[clear-text]")
{
    writer->charOrientation(0, 1, 1, 0);

    REQUIRE(stream.str() == "CharOri 0 1 1 0;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes text path", "[clear-text]")
{
    using Case = ClearTextCase<cgm::TextPath>;
    const Case test = GENERATE(
        Case{cgm::TextPath::Right, "TextPath Right;\n"},
        Case{cgm::TextPath::Left, "TextPath Left;\n"},
        Case{cgm::TextPath::Up, "TextPath Up;\n"},
        Case{cgm::TextPath::Down, "TextPath Down;\n"});

    writer->textPath(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes text alignment", "[clear-text]")
{
    struct Case
    {
        cgm::HorizAlign horizontal;
        cgm::VertAlign vertical;
        float horizontalOffset;
        float verticalOffset;
        const char *expected;
    };

    const Case test = GENERATE(
        Case{cgm::HorizAlign::Normal, cgm::VertAlign::Normal, 0.1f, 0.2f,
            "TextAlign NormHoriz NormVert 0.1 0.2;\n"},
        Case{cgm::HorizAlign::Left, cgm::VertAlign::Top, 0.0f, 0.0f,
            "TextAlign Left Top 0 0;\n"},
        Case{cgm::HorizAlign::Center, cgm::VertAlign::Cap, 0.0f, 0.0f,
            "TextAlign Ctr Cap 0 0;\n"},
        Case{cgm::HorizAlign::Right, cgm::VertAlign::Half, 0.0f, 0.0f,
            "TextAlign Right Half 0 0;\n"},
        Case{cgm::HorizAlign::Continuous, cgm::VertAlign::Base, 0.0f, 0.0f,
            "TextAlign ContHoriz Base 0 0;\n"},
        Case{cgm::HorizAlign::Normal, cgm::VertAlign::Bottom, 0.0f, 0.0f,
            "TextAlign NormHoriz Bottom 0 0;\n"},
        Case{cgm::HorizAlign::Normal, cgm::VertAlign::Continuous, 0.0f, 0.0f,
            "TextAlign NormHoriz ContVert 0 0;\n"});

    writer->textAlignment(test.horizontal, test.vertical, test.horizontalOffset, test.verticalOffset);

    REQUIRE(stream.str() == test.expected);
}

// character set index
// alternate character set index
// full bundle index
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes interior style", "[clear-text]")
{
    using Case = ClearTextCase<cgm::InteriorStyle>;
    const Case test = GENERATE(
        Case{cgm::InteriorStyle::Hollow, "IntStyle Hollow;\n"},
        Case{cgm::InteriorStyle::Solid, "IntStyle Solid;\n"},
        Case{cgm::InteriorStyle::Pattern, "IntStyle Pat;\n"},
        Case{cgm::InteriorStyle::Hatch, "IntStyle Hatch;\n"},
        Case{cgm::InteriorStyle::Empty, "IntStyle Empty;\n"});

    writer->interiorStyle(test.value);

    REQUIRE(stream.str() == test.expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes fill color", "[clear-text]")
{
    writer->fillColor(6);

    REQUIRE(stream.str() == "FillColr 6;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes hatch index", "[clear-text]")
{
    writer->hatchIndex(6);

    REQUIRE(stream.str() == "HatchIndex 6;\n");
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes pattern index", "[clear-text]")
{
    writer->patternIndex(6);

    REQUIRE(stream.str() == "PatIndex 6;\n");
}

// edge bundle index
// edge type
// edge width
// edge color
// edge visibility
// fill reference point
// pattern table
// pattern size
TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text maps normalized colours into the declared component extent", "[clear-text]")
{
    writer->colorPrecisionClearText(4095);
    writer->colorValueExtent(100, 1100, 200, 2200, 300, 3300);
    const std::string expected = stream.str() + "ColrTable 3 100 1200 3300;\n";

    writer->colorTable(3, {{0.0f, 0.5f, 1.0f}});

    REQUIRE(stream.str() == expected);
}

TEST_CASE_METHOD(ClearTextWriterFixture, "Clear text encodes color table", "[clear-text]")
{
    std::vector<cgm::Color> colors{{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};

    writer->colorTable(6, colors);

    REQUIRE(stream.str() == "ColrTable 6 0 0 0 255 0 0 0 255 0 0 0 255 255 255 255;\n");
}

// aspect source flags
// escape
// message
// application data
//----- Addendum 1
// begin segment
// end segment
// name precision
// maximum vdc extent
// segment priority extent
// device viewport
// device viewport specification mode
// device viewport mapping
// line representation
// marker representation
// text representation
// fill representation
// edge representation
// line clipping mode
// marker clipping mode
// edge clipping mode
// begin figure
// end figure
// new region
// save primitive context
// restore primitive context
// circular arc center reversed
// connecting edge
// pick identifier
// copy segment
// inheritance filter
// clip inheritance
// segment transformation
// segment highlighting
// segment display priority
// segment pick priority
